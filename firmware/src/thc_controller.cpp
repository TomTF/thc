// ============================================================
// thc_controller.cpp
//
// Regelprinzip: Lichtbogenspannung ~ Bogenlänge.
//   V_ist > V_soll  -> Brenner zu HOCH  -> nach unten korrigieren
//   V_ist < V_soll  -> Brenner zu TIEF  -> nach oben korrigieren
//
// Offset-Konvention: sOffset = vom THC netto eingefügte Schritte.
//   > 0: Brenner steht physisch HÖHER, als FluidNC glaubt
//   < 0: Brenner steht physisch TIEFER, als FluidNC glaubt
//
// Sicherheitslogik:
//  - Regelung nur bei: Enable UND Arc-OK UND Pierce-Delay abgelaufen
//    UND plausibler Spannung UND ADC gesund UND kein Corner-Lock
//  - M63 (Enable weg) bei brennendem Bogen -> HOLD: Höhe einfrieren.
//    KEIN Rückzug im Schnitt (sonst taucht der Brenner bei positivem Offset).
//  - Bogen aus -> RETRACT, richtungsabhängig:
//      Offset < 0: sofort nach oben ausgleichen (sicher)
//      Offset > 0: NIE aktiv abwärts fahren; stattdessen die nächste
//                  Aufwärtsbewegung von FluidNC um den Offset kürzen
//  - Übergabe an FluidNC erst bei Offset 0, Generator im Ziel und
//    Z seit MUX_QUIET_MS ruhig; Umschaltung mit Rücklesen des Mux.
//  - Mux = THC solange ein Rest-Offset besteht; ein neuer Schnitt
//    (Enable + Arc) übernimmt den Rest-Offset nahtlos.
// ============================================================
#include "thc_controller.h"
#include "thc_config.h"
#include "thc_settings.h"
#include "step_engine.h"
#include "arc_sensor.h"

namespace ThcController {

static ThcState   sState  = ThcState::PASSTHROUGH;
static HoldReason sReason = HoldReason::NONE;
static int32_t  sOffset = 0;          // netto vom THC eingefügte Schritte
static int32_t  sOffsetAtStart = 0;   // Offset bei Beginn des aktuellen Schnitts
static float    sFrac = 0.0f;
static uint32_t sStateSinceMs = 0;
static uint32_t sLastZActMs = 0;

static bool sEnable = false, sArcOk = false;
static uint8_t sEnableCnt = 0, sArcCnt = 0;

static float sXYv = 0.0f, sXYref = 0.0f;
static bool  sMuxFault = false;        // verriegelt: THC bleibt aus bis Quittierung (Taster 2 s) oder Neustart
static int32_t sLostSteps = 0;        // bei Fehler verworfene Korrektur (Z-Position prüfen!)
static uint32_t sLastLoopUs = 0;
static uint32_t sAmbiguous = 0;

static void setState(ThcState st) {
  if (st != sState) sStateSinceMs = millis();
  sState = st;
  if (st != ThcState::HOLD) sReason = HoldReason::NONE;
}

static void hold(HoldReason r) {
  if (sState != ThcState::HOLD) sStateSinceMs = millis();
  sState = ThcState::HOLD;
  sReason = r;
}

static bool readDebounced(int pin, bool activeLow, uint8_t& cnt) {
  bool raw = digitalRead(pin);
  bool active = activeLow ? !raw : raw;
  if (active) { if (cnt < 4) cnt++; }
  else        { if (cnt > 0) cnt--; }
  return cnt >= 3;
}

void begin() {
  pinMode(PIN_THC_ENABLE, INPUT_PULLUP);
  pinMode(PIN_ARC_OK,     INPUT_PULLUP);
  pinMode(PIN_LED,        OUTPUT);
  sState = ThcState::PASSTHROUGH;
  sStateSinceMs = millis();
}

// ---------- XY-Geschwindigkeit / Corner-Lock ----------
static void updateXY(float dt) {
  int32_t dx, dy;
  StepEngine::fetchXYDelta(dx, dy);
  if (gSettings.stepsPerMmXY <= 0.0f) { sXYv = 0.0f; return; }
  float mm = sqrtf((float)dx * dx + (float)dy * dy) / gSettings.stepsPerMmXY;
  sXYv += 0.2f * (mm / dt - sXYv);     // ~25 ms Glättung
  // Referenz langsam (10 %/s) nachführen: ein Vorschub-Override sperrt nicht dauerhaft
  if (sXYv < sXYref) sXYref -= sXYref * 0.10f * dt;
}

static bool cornerLocked() {
  if (gSettings.stepsPerMmXY <= 0.0f || gSettings.cornerPct <= 0.0f) return false;
  if (sXYv > sXYref) sXYref = sXYv;    // Schnittgeschwindigkeit = Maximum (langsam nachgeführt)
  if (sXYref < 1.0f) return false;     // noch keine Referenz
  return sXYv < sXYref * gSettings.cornerPct * 0.01f;
}

// ---------- Regler ----------
static void applyCorrection(float dt) {
  float v = ArcSensor::volts();
  float err = v - gSettings.targetVolts;      // >0: zu hoch -> runter

  if (!ArcSensor::healthy())                        { hold(HoldReason::ADC); return; }
  if (cornerLocked())                               { hold(HoldReason::CORNER); return; }
  if (ArcSensor::dvdt() > gSettings.antiDiveDvDt)   { hold(HoldReason::DIVE); return; }
  if (v < ARC_V_MIN_VALID || v > ARC_V_MAX_VALID)   { hold(HoldReason::VOLTAGE); return; }

  if (fabsf(err) <= gSettings.deadbandVolts) return;

  // P-Regler: Korrekturgeschwindigkeit [mm/s], nach UNTEN bei err > 0
  float velMmS = -gSettings.gain * err;
  if (velMmS >  gSettings.maxSpeed) velMmS =  gSettings.maxSpeed;
  if (velMmS < -gSettings.maxSpeed) velMmS = -gSettings.maxSpeed;

  float deltaStepsF = velMmS * gSettings.stepsPerMm * dt + sFrac;
  int32_t deltaSteps = (int32_t)deltaStepsF;
  sFrac = deltaStepsF - (float)deltaSteps;
  if (deltaSteps == 0) return;

  // Offsetbegrenzung relativ zur Höhe bei Schnittbeginn: nach oben maxOffset,
  // nach unten nur maxDown (Schutz bei falscher Skalierung/Richtung: Düse nicht ins Blech)
  int32_t maxUp   = (int32_t)(gSettings.maxOffsetMm * gSettings.stepsPerMm);
  int32_t maxDown = (int32_t)(gSettings.maxDownMm * gSettings.stepsPerMm);
  int32_t rel    = sOffset - sOffsetAtStart;
  int32_t newRel = rel + deltaSteps;
  if (newRel >  maxUp)   deltaSteps =  maxUp - rel;
  if (newRel < -maxDown) deltaSteps = -maxDown - rel;
  if (deltaSteps == 0) return;

  sOffset += deltaSteps;
  StepEngine::moveRelative(deltaSteps);
}

static bool holdCleared() {
  float v = ArcSensor::volts();
  switch (sReason) {
    case HoldReason::ENABLE_OFF: return sEnable;
    case HoldReason::ADC:        return ArcSensor::healthy();
    case HoldReason::CORNER:     return !cornerLocked();
    case HoldReason::DIVE:
    case HoldReason::VOLTAGE:
      return v >= ARC_V_MIN_VALID && v <= ARC_V_MAX_VALID &&
             ArcSensor::dvdt() < gSettings.antiDiveDvDt * 0.5f &&
             millis() - sStateSinceMs > 50;
    default: return true;
  }
}

// Wechsel auf FluidNC fehlgeschlagen/inkonsistent -> sicherer Zustand
static void muxError() {
  sMuxFault = true;
  // physisch - FluidNC = Offset minus noch nicht ausgeführte Schritte
  sLostSteps = sOffset - StepEngine::distanceToGo();
  if (sLostSteps != 0)
    Serial.printf("WARNUNG: Z-Position weicht um %.2f mm von FluidNC ab - neu referenzieren!\n",
                  sLostSteps / gSettings.stepsPerMm);
  StepEngine::forceFluidnc();
  sOffset = 0;
  sFrac = 0.0f;
  setState(ThcState::PASSTHROUGH);
}

void loop200Hz() {
  // Gemessene Zykluszeit (falls ein I2C-Timeout die Schleife verlängert hat)
  const uint32_t nowUs = micros();
  float dt = sLastLoopUs ? (nowUs - sLastLoopUs) * 1e-6f : 1.0f / (float)CONTROL_LOOP_HZ;
  sLastLoopUs = nowUs;
  if (dt < 0.001f) dt = 0.001f;
  if (dt > 0.05f)  dt = 0.05f;
  const uint32_t now = millis();

  sEnable = readDebounced(PIN_THC_ENABLE, ENABLE_ACTIVE_LOW, sEnableCnt);
  sArcOk  = readDebounced(PIN_ARC_OK,     ARC_OK_ACTIVE_LOW, sArcCnt);
  ArcSensor::poll();
  updateXY(dt);

  int32_t fn = StepEngine::fetchFluidncDelta();
  if (fn != 0) sLastZActMs = now;
  const bool zQuiet = (now - sLastZActMs) >= MUX_QUIET_MS;
  const bool muxThc = StepEngine::muxIsThc();

  // Plausibilität des Zählers: so viele Schritte in 5 ms sind unmöglich
  if (fn > FN_DELTA_MAX || fn < -FN_DELTA_MAX) {
    Serial.printf("FEHLER: FluidNC-Z-Delta %ld unplausibel\n", (long)fn);
    if (muxThc) { muxError(); return; }
    fn = 0;
  }

  // Hardware-Rücklesen: Mux muss dort stehen, wo die Firmware ihn erwartet
  if (muxThc && !StepEngine::muxReadback()) {
    Serial.println(F("FEHLER: Mux-Rücklesen LOW bei THC-Betrieb"));
    muxError();
    return;
  }

  // FluidNC-Schritte: bei Mux=THC weiterreichen, sonst nur mitbuchen
  auto follow = [&](int32_t d) {
    if (d == 0) return;
    if (muxThc) StepEngine::moveRelative(d);
    else        StepEngine::syncPosition(d);
  };

  switch (sState) {
    case ThcState::PASSTHROUGH:
      follow(fn);
      if (sEnable && !sMuxFault) setState(ThcState::WAIT_ARC);   // verriegelter Fehler: THC bleibt aus
      break;

    case ThcState::WAIT_ARC:
      follow(fn);
      if (!sEnable)    { setState(muxThc ? ThcState::RETRACT : ThcState::PASSTHROUGH); break; }
      if (sArcOk)        setState(ThcState::PIERCE_DELAY);
      break;

    case ThcState::PIERCE_DELAY:
      follow(fn);
      if (!sEnable)    { setState(muxThc ? ThcState::RETRACT : ThcState::PASSTHROUGH); break; }
      if (!sArcOk)     { setState(ThcState::WAIT_ARC); break; }
      if (now - sStateSinceMs < gSettings.pierceDelayMs || !ArcSensor::healthy()) break;
      if (muxThc) {
        // Rest-Offset aus dem vorigen Schnitt: Mux steht schon auf THC
        sOffsetAtStart = sOffset;
        sXYref = 0.0f;
        setState(ThcState::ACTIVE);
      } else if (zQuiet) {
        bool amb = false;
        StepEngine::Switch r = StepEngine::switchToThc(amb);
        if (r == StepEngine::Switch::OK) {
          if (amb) sAmbiguous++;
          sOffset = 0; sOffsetAtStart = 0; sFrac = 0.0f;
          sXYref = 0.0f;
          setState(ThcState::ACTIVE);
        } else if (r == StepEngine::Switch::REFUSED) {
          // SELECT-Pegel kommt am Mux nicht an -> THC bleibt aus
          Serial.println(F("FEHLER: Mux-Umschaltung nicht rücklesbar (R12/R14/U2 prüfen)"));
          sMuxFault = true;
          setState(ThcState::PASSTHROUGH);
        }
      }
      break;

    case ThcState::ACTIVE:
    case ThcState::HOLD:
      follow(fn);
      if (!sArcOk)  { setState(ThcState::RETRACT); break; }
      if (!sEnable) { hold(HoldReason::ENABLE_OFF); break; }   // M63 im Schnitt: einfrieren
      if (sState == ThcState::HOLD) {
        if (holdCleared()) setState(ThcState::ACTIVE);
      } else {
        applyCorrection(dt);
      }
      break;

    case ThcState::RETRACT: {
      // Offset < 0 (THC hat abgesenkt): sofort nach oben ausgleichen
      if (sOffset < 0) {
        StepEngine::moveRelative(-sOffset);
        sOffset = 0;
      }
      // Offset > 0: Aufwärtsbewegung von FluidNC um den Offset kürzen
      int32_t d = fn;
      if (d > 0 && sOffset > 0) {
        int32_t absorb = d < sOffset ? d : sOffset;
        sOffset -= absorb;
        d       -= absorb;
      }
      if (d != 0) StepEngine::moveRelative(d);
      sFrac = 0.0f;

      if (sEnable && sArcOk) { setState(ThcState::PIERCE_DELAY); break; }  // neuer Schnitt
      if (sOffset == 0 && zQuiet && StepEngine::distanceToGo() == 0) {
        bool amb = false;
        if (StepEngine::switchToFluidnc(amb) == StepEngine::Switch::OK) {
          if (amb) sAmbiguous++;
          setState(sEnable ? ThcState::WAIT_ARC : ThcState::PASSTHROUGH);
        }
      }
      break;
    }
  }

  // Status-LED: an = ACTIVE, blinkend = WAIT/PIERCE/HOLD/RETRACT, aus = PASSTHROUGH
  bool led;
  switch (sState) {
    case ThcState::ACTIVE:      led = true; break;
    case ThcState::PASSTHROUGH: led = sMuxFault ? ((now / 100) & 1) : false; break;
    default:                    led = (now / 250) & 1; break;
  }
  digitalWrite(PIN_LED, led);
}

ThcState state()        { return sState; }
HoldReason holdReason() { return sReason; }

const char* stateName() {
  switch (sState) {
    case ThcState::PASSTHROUGH:  return "AUS";
    case ThcState::WAIT_ARC:     return "WARTE ARC";
    case ThcState::PIERCE_DELAY: return "PIERCE";
    case ThcState::ACTIVE:       return "AKTIV";
    case ThcState::RETRACT:      return "RUECKZUG";
    case ThcState::HOLD:
      switch (sReason) {
        case HoldReason::ENABLE_OFF: return "HOLD EN";
        case HoldReason::DIVE:       return "HOLD DIVE";
        case HoldReason::CORNER:     return "HOLD ECKE";
        case HoldReason::VOLTAGE:    return "HOLD SPG";
        case HoldReason::ADC:        return "HOLD ADC";
        default:                     return "HOLD";
      }
  }
  return "?";
}

float offsetMm()   { return (float)sOffset / gSettings.stepsPerMm; }
float xySpeed()    { return sXYv; }
bool  enableInput(){ return sEnable; }
bool  arcOkInput() { return sArcOk; }
bool  muxFault()   { return sMuxFault; }
float lostMm()     { return (float)sLostSteps / gSettings.stepsPerMm; }
void  ackFault()   { sMuxFault = false; sLostSteps = 0; }
uint32_t ambiguousSwitches() { return sAmbiguous; }

}  // namespace ThcController
