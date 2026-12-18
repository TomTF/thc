// ============================================================
// thc_controller.cpp
//
// Control principle: arc voltage ~ arc length.
//   V_actual > V_target  -> torch too HIGH -> correct downward
//   V_actual < V_target  -> torch too LOW  -> correct upward
//
// Offset convention: sOffset = net steps inserted by the THC.
//   > 0: torch is physically HIGHER than FluidNC thinks
//   < 0: torch is physically LOWER than FluidNC thinks
//
// Safety logic:
//  - Control only with: enable AND Arc-OK AND pierce delay elapsed
//    AND plausible voltage AND ADC healthy AND no corner lock
//  - M63 (enable gone) while the arc is burning -> HOLD: freeze height.
//    NO retract during the cut (otherwise the torch dives with a positive offset).
//  - Arc off -> RETRACT, depending on direction:
//      offset < 0: compensate upward immediately (safe)
//      offset > 0: NEVER actively move down; instead shorten the next
//                  upward move from FluidNC by the offset
//  - Hand over to FluidNC only at offset 0, generator at target and
//    Z quiet for MUX_QUIET_MS; switching with mux readback.
//  - Mux = THC as long as a residual offset exists; a new cut
//    (enable + arc) takes over the residual offset without a jump.
// ============================================================
#include "thc_controller.h"
#include "thc_config.h"
#include "thc_settings.h"
#include "step_engine.h"
#include "arc_sensor.h"

namespace ThcController {

static ThcState   sState  = ThcState::PASSTHROUGH;
static HoldReason sReason = HoldReason::NONE;
static int32_t  sOffset = 0;          // net steps inserted by the THC
static int32_t  sOffsetAtStart = 0;   // offset at the start of the current cut
static float    sFrac = 0.0f;
static uint32_t sStateSinceMs = 0;
static uint32_t sLastZActMs = 0;

static bool sEnable = false, sArcOk = false;
static uint8_t sEnableCnt = 0, sArcCnt = 0;

static float sXYv = 0.0f, sXYref = 0.0f;
static bool  sMuxFault = false;        // latched: THC stays off until acknowledged (button 2 s) or restart
static int32_t sLostSteps = 0;        // correction discarded on fault (check Z position!)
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

// ---------- XY speed / corner lock ----------
static void updateXY(float dt) {
  int32_t dx, dy;
  StepEngine::fetchXYDelta(dx, dy);
  if (gSettings.stepsPerMmXY <= 0.0f) { sXYv = 0.0f; return; }
  float mm = sqrtf((float)dx * dx + (float)dy * dy) / gSettings.stepsPerMmXY;
  sXYv += 0.2f * (mm / dt - sXYv);     // ~25 ms smoothing
  // Let the reference follow slowly (10 %/s): a feed override does not lock permanently
  if (sXYv < sXYref) sXYref -= sXYref * 0.10f * dt;
}

static bool cornerLocked() {
  if (gSettings.stepsPerMmXY <= 0.0f || gSettings.cornerPct <= 0.0f) return false;
  if (sXYv > sXYref) sXYref = sXYv;    // cut speed = maximum (follows slowly)
  if (sXYref < 1.0f) return false;     // no reference yet
  return sXYv < sXYref * gSettings.cornerPct * 0.01f;
}

// ---------- Controller ----------
static void applyCorrection(float dt) {
  float v = ArcSensor::volts();
  float err = v - gSettings.targetVolts;      // >0: too high -> down

  if (!ArcSensor::healthy())                        { hold(HoldReason::ADC); return; }
  if (cornerLocked())                               { hold(HoldReason::CORNER); return; }
  if (ArcSensor::dvdt() > gSettings.antiDiveDvDt)   { hold(HoldReason::DIVE); return; }
  if (v < ARC_V_MIN_VALID || v > ARC_V_MAX_VALID)   { hold(HoldReason::VOLTAGE); return; }

  if (fabsf(err) <= gSettings.deadbandVolts) return;

  // P controller: correction speed [mm/s], DOWNWARD when err > 0
  float velMmS = -gSettings.gain * err;
  if (velMmS >  gSettings.maxSpeed) velMmS =  gSettings.maxSpeed;
  if (velMmS < -gSettings.maxSpeed) velMmS = -gSettings.maxSpeed;

  float deltaStepsF = velMmS * gSettings.stepsPerMm * dt + sFrac;
  int32_t deltaSteps = (int32_t)deltaStepsF;
  sFrac = deltaStepsF - (float)deltaSteps;
  if (deltaSteps == 0) return;

  // Offset limit relative to the height at the start of the cut: upward maxOffset,
  // downward only maxDown (protection against wrong scaling/direction: nozzle not into the sheet)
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

// Switch to FluidNC failed/inconsistent -> safe state
static void muxError() {
  sMuxFault = true;
  // physical - FluidNC = offset minus steps not yet executed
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
  // Measured cycle time (in case an I2C timeout made the loop longer)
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

  // Counter plausibility: this many steps in 5 ms are impossible
  if (fn > FN_DELTA_MAX || fn < -FN_DELTA_MAX) {
    Serial.printf("FEHLER: FluidNC-Z-Delta %ld unplausibel\n", (long)fn);
    if (muxThc) { muxError(); return; }
    fn = 0;
  }

  // Hardware readback: the mux must be where the firmware expects it
  if (muxThc && !StepEngine::muxReadback()) {
    Serial.println(F("FEHLER: Mux-Rücklesen LOW bei THC-Betrieb"));
    muxError();
    return;
  }

  // FluidNC steps: pass on when mux=THC, otherwise only track them
  auto follow = [&](int32_t d) {
    if (d == 0) return;
    if (muxThc) StepEngine::moveRelative(d);
    else        StepEngine::syncPosition(d);
  };

  switch (sState) {
    case ThcState::PASSTHROUGH:
      follow(fn);
      if (sEnable && !sMuxFault) setState(ThcState::WAIT_ARC);   // latched fault: THC stays off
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
        // Residual offset from the previous cut: mux is already on THC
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
          // SELECT level does not reach the mux -> THC stays off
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
      if (!sEnable) { hold(HoldReason::ENABLE_OFF); break; }   // M63 during the cut: freeze
      if (sState == ThcState::HOLD) {
        if (holdCleared()) setState(ThcState::ACTIVE);
      } else {
        applyCorrection(dt);
      }
      break;

    case ThcState::RETRACT: {
      // Offset < 0 (THC has lowered the torch): compensate upward immediately
      if (sOffset < 0) {
        StepEngine::moveRelative(-sOffset);
        sOffset = 0;
      }
      // Offset > 0: shorten FluidNC's upward move by the offset
      int32_t d = fn;
      if (d > 0 && sOffset > 0) {
        int32_t absorb = d < sOffset ? d : sOffset;
        sOffset -= absorb;
        d       -= absorb;
      }
      if (d != 0) StepEngine::moveRelative(d);
      sFrac = 0.0f;

      if (sEnable && sArcOk) { setState(ThcState::PIERCE_DELAY); break; }  // new cut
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

  // Status LED: on = ACTIVE, blinking = WAIT/PIERCE/HOLD/RETRACT, off = PASSTHROUGH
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
