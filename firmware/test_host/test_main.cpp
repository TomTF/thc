// ============================================================
// PC-Simulationstest für die THC-Firmware (kein Gerät nötig)
//
// Kompiliert die ECHTEN Dateien src/step_engine.cpp und
// src/thc_controller.cpp gegen nachgebildete ESP32-Hardware und
// simuliert dazu: FluidNC (Z-Schritte, PCNT-Zähler mit Grenzwert-Reset),
// den Multiplexer 74ACT157, den Z-Motor (physische Position) und ein
// Blech, dessen Höhe sich ändert (Lichtbogenspannung ~ Abstand).
//
// Bauen + starten (MinGW/GCC):  siehe run_tests.sh
// ============================================================
#include <Arduino.h>
#include <driver/pcnt.h>
#include <cstdlib>
#include <string>
#include <vector>
#include "thc_config.h"
#include "thc_settings.h"
#include "step_engine.h"
#include "arc_sensor.h"
#include "thc_controller.h"

ThcSettings gSettings;
SerialMock Serial;
GpioDev GPIO;

// ------------------------------------------------------------ Simulationszustand
static uint64_t tUs = 0;
static uint32_t gpioOut = 0;
static bool enOn = false, arcOn = false, fnDirLevel = DIR_UP_LEVEL, readbackFault = false;
static int16_t pcnt[3] = {0, 0, 0};
static long phys = 0;          // physische Z-Position (Schritte, + = oben)
static long fnPos = 0;         // Z-Position laut FluidNC
static long fnTarget = 0;
static int fnTicksPerStep = 4; // 10 000 Schritte/s = 25 mm/s
static int fnPhase = 0;
static int xyTicksPerStep = 0; // 0 = keine XY-Bewegung
static int xyPhase = 0;
static void (*isrFn)() = nullptr;
static hw_timer_t timerObj;

// Blech: Höhe in Schritten
static double plateBase = 0, plateRampPerMs = 0, plateJump = 0;
static double plateNow() { return plateBase + plateJump; }

// Messgrößen
static long espRisingEdges = 0, espDirChanges = 0;
static long spuriousSteps = 0, dirSetupViolations = 0, selToggles = 0;
static uint64_t lastEffDirChangeUs = 0, espStepRiseUs = 0, espStepFallUs = 0;
static long minPulseHighUs = 1000000, minPulseLowUs = 1000000;
static int failures = 0, checks = 0;

#define CHECK(cond, ...) do { checks++; if (!(cond)) { failures++; printf("  FEHLER: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

// ------------------------------------------------------------ Arduino-Ersatz
uint32_t millis() { return (uint32_t)(tUs / 1000); }
uint32_t micros() { return (uint32_t)tUs; }
void delayMicroseconds(uint32_t) {}
void pinMode(int, int) {}
static bool bit(uint32_t v, int b) { return (v >> b) & 1; }

static void onGpioChange(uint32_t oldV, uint32_t newV) {
  bool selO = bit(oldV, PIN_MUX_SELECT), selN = bit(newV, PIN_MUX_SELECT);
  if (selO != selN) selToggles++;
  bool effStepO = selO ? bit(oldV, PIN_ZSTEP_OUT) : false;
  bool effStepN = selN ? bit(newV, PIN_ZSTEP_OUT) : false;
  bool effDirO = selO ? bit(oldV, PIN_ZDIR_OUT) : fnDirLevel;
  bool effDirN = selN ? bit(newV, PIN_ZDIR_OUT) : fnDirLevel;
  if (effDirO != effDirN) lastEffDirChangeUs = tUs;
  if (!effStepO && effStepN) {                  // steigende Flanke am Treiber
    if (selO != selN) spuriousSteps++;           // durch Umschalten entstanden
    if (tUs - lastEffDirChangeUs < 20) dirSetupViolations++;
    phys += (effDirN == DIR_UP_LEVEL) ? 1 : -1;
  }
  // Pulsbreiten des ESP32-Generators
  bool sO = bit(oldV, PIN_ZSTEP_OUT), sN = bit(newV, PIN_ZSTEP_OUT);
  if (bit(oldV, PIN_ZDIR_OUT) != bit(newV, PIN_ZDIR_OUT)) espDirChanges++;
  if (!sO && sN) {
    espRisingEdges++;
    if (espStepFallUs && (long)(tUs - espStepFallUs) < minPulseLowUs) minPulseLowUs = (long)(tUs - espStepFallUs);
    espStepRiseUs = tUs;
  }
  if (sO && !sN) {
    if ((long)(tUs - espStepRiseUs) < minPulseHighUs) minPulseHighUs = (long)(tUs - espStepRiseUs);
    espStepFallUs = tUs;
  }
}
void sim_gpio_set(uint32_t m) { uint32_t o = gpioOut; gpioOut |= m; if (o != gpioOut) onGpioChange(o, gpioOut); }
void sim_gpio_clr(uint32_t m) { uint32_t o = gpioOut; gpioOut &= ~m; if (o != gpioOut) onGpioChange(o, gpioOut); }
void digitalWrite(int pin, int v) { if (v) sim_gpio_set(1u << pin); else sim_gpio_clr(1u << pin); }
int digitalRead(int pin) {
  switch (pin) {
    case PIN_THC_ENABLE:   return enOn ? LOW : HIGH;     // Optokoppler zieht auf GND
    case PIN_ARC_OK:       return arcOn ? LOW : HIGH;
    case PIN_ZDIR_IN:      return fnDirLevel ? HIGH : LOW;
    case PIN_MUX_READBACK: return readbackFault ? LOW : (int)bit(gpioOut, PIN_MUX_SELECT);
    default:               return (int)bit(gpioOut, pin);
  }
}
hw_timer_t* timerBegin(int, int, bool) { return &timerObj; }
void timerAttachInterrupt(hw_timer_t*, void (*fn)(), bool) { isrFn = fn; }
void timerAlarmWrite(hw_timer_t*, uint64_t, bool) {}
void timerAlarmEnable(hw_timer_t*) {}

// ------------------------------------------------------------ PCNT-Ersatz (Hardware-Verhalten)
esp_err_t pcnt_unit_config(const pcnt_config_t*) { return 0; }
esp_err_t pcnt_set_filter_value(pcnt_unit_t, uint16_t) { return 0; }
esp_err_t pcnt_filter_enable(pcnt_unit_t) { return 0; }
esp_err_t pcnt_counter_pause(pcnt_unit_t) { return 0; }
esp_err_t pcnt_counter_clear(pcnt_unit_t u) { pcnt[u] = 0; return 0; }
esp_err_t pcnt_counter_resume(pcnt_unit_t) { return 0; }
esp_err_t pcnt_get_counter_value(pcnt_unit_t u, int16_t* v) { *v = pcnt[u]; return 0; }
static void pcntCount(int u, int d) {
  int v = pcnt[u] + d;
  if (v >= 32767 || v <= -32768) v = 0;          // ESP32: Reset auf 0 bei h_lim/l_lim
  pcnt[u] = (int16_t)v;
}

// ------------------------------------------------------------ Lichtbogen-Sensor (Ersatz)
static const double V_PER_MM = 5.0, CUT_H_MM = 1.5;
static double sV = 0, sPrevV = 0, sDvdt = 0;
namespace ArcSensor {
bool begin() { return true; }
void poll() {
  double v = 0;
  if (arcOn) v = gSettings.targetVolts + V_PER_MM * ((phys - plateNow()) / gSettings.stepsPerMm - CUT_H_MM);
  sDvdt += 0.2 * ((v - sPrevV) / 0.005 - sDvdt);
  sPrevV = v;
  sV = v;
}
float volts() { return (float)sV; }
float dvdt() { return (float)sDvdt; }
bool healthy() { return true; }
}

// ------------------------------------------------------------ FluidNC + Zeitschritt
static bool fnPendingDir = false;
static void fluidncTick() {
  if (xyTicksPerStep && ++xyPhase >= xyTicksPerStep) { xyPhase = 0; pcntCount(1, 1); }
  if (fnPos == fnTarget) return;
  int d = fnTarget > fnPos ? 1 : -1;
  bool lvl = (d > 0) == DIR_UP_LEVEL;
  if (lvl != fnDirLevel) {                      // DIR setzen, Schritt erst im nächsten Tick
    bool sel = bit(gpioOut, PIN_MUX_SELECT);
    fnDirLevel = lvl;
    if (!sel) lastEffDirChangeUs = tUs;
    fnPendingDir = true;
    return;
  }
  if (fnPendingDir) { fnPendingDir = false; fnPhase = 0; }
  if (++fnPhase < fnTicksPerStep) return;
  fnPhase = 0;
  pcntCount(0, (fnDirLevel == HIGH) == true ? 1 : -1);   // PCNT: DIR high = +1
  if (!bit(gpioOut, PIN_MUX_SELECT)) {
    if (tUs - lastEffDirChangeUs < 20) dirSetupViolations++;
    phys += d;
  }
  fnPos += d;
}

struct Watch { long minPhys = 0x7fffffffL, maxPhys = -0x7fffffffL; bool sawHoldDive = false, sawHoldCorner = false, sawActive = false; };
static Watch W;
static uint64_t tick = 0;
static void runMs(double ms) {
  long n = (long)(ms * 40);
  for (long i = 0; i < n; i++) {
    tUs += 25;
    tick++;
    plateBase += plateRampPerMs / 40.0;
    isrFn();
    fluidncTick();
    if (tick % 200 == 0) {
      ThcController::loop200Hz();
      if (phys < W.minPhys) W.minPhys = phys;
      if (phys > W.maxPhys) W.maxPhys = phys;
      const char* s = ThcController::stateName();
      if (!strcmp(s, "HOLD DIVE")) W.sawHoldDive = true;
      if (!strcmp(s, "HOLD ECKE")) W.sawHoldCorner = true;
      if (!strcmp(s, "AKTIV")) W.sawActive = true;
    }
  }
}
static void resetWatch() { W = Watch(); }
static void moveFluidnc(long target, double timeoutMs = 20000) {
  fnTarget = target;
  double t = 0;
  while (fnPos != fnTarget && t < timeoutMs) { runMs(5); t += 5; }
}
static long mm(double v) { return (long)lround(v * gSettings.stepsPerMm); }
static std::string st() { return ThcController::stateName(); }

// Schnitt einleiten: Z auf Schnitthöhe, Bogen an, M62, warten bis AKTIV
static void startCut(long cutHeightAbs) {
  moveFluidnc(cutHeightAbs);
  runMs(30);
  arcOn = true;  runMs(100);
  enOn = true;   runMs(700);
}
// Schnitt beenden: M63, Bogen aus, Freifahrt nach oben
static void endCut(long upAbs) {
  enOn = false;  runMs(100);
  arcOn = false; runMs(200);
  moveFluidnc(upAbs);
  runMs(200);
}
static void checkHandover(const char* name) {
  CHECK(st() == "AUS", "%s: Zustand am Ende '%s' statt AUS", name, st().c_str());
  CHECK(!bit(gpioOut, PIN_MUX_SELECT), "%s: Mux steht am Ende nicht auf FluidNC", name);
  CHECK(phys == fnPos, "%s: Z-Position verloren: physisch %ld, FluidNC %ld (Differenz %ld Schritte)", name, phys, fnPos, phys - fnPos);
}

int main() {
  gSettings = ThcSettings();
  float v = gSettings.zRapid > gSettings.maxSpeed ? gSettings.zRapid : gSettings.maxSpeed;
  StepEngine::begin(gSettings.stepsPerMm, v, gSettings.accel);
  ThcController::begin();
  const long TOP = mm(15.0);
  phys = fnPos = fnTarget = TOP;
  plateBase = 0;

  printf("== T0 Schrittgenerator allein: 1 / 400 / 4000 / -4000 Schritte, danach Ruhe\n");
  for (long n : {1L, 400L, 4000L, -4000L, -1L}) {
    long e0 = espRisingEdges, d0 = espDirChanges;
    StepEngine::moveRelative((int32_t)n);
    for (int k = 0; k < 40 * 3000; k++) { tUs += 25; isrFn(); }       // 3 s nur ISR
    long steps = espRisingEdges - e0;
    CHECK(StepEngine::distanceToGo() == 0, "T0: %ld Schritte nicht erreicht (Rest %ld)", n, (long)StepEngine::distanceToGo());
    CHECK(steps == labs(n), "T0: für %ld Schritte %ld Pulse ausgegeben (Überschwingen/Pendeln)", n, steps);
    long e1 = espRisingEdges;
    for (int k = 0; k < 40 * 1000; k++) { tUs += 25; isrFn(); }
    CHECK(espRisingEdges == e1, "T0: nach %ld Schritten weitere %ld Pulse in Ruhe", n, espRisingEdges - e1);
    printf("   %6ld Schritte -> %ld Pulse, %ld DIR-Wechsel\n", n, steps, espDirChanges - d0);
  }

  printf("== T0b Zieländerung während der Fahrt (+4000, nach 80 ms -3000)\n");
  {
    long e0 = espRisingEdges;
    long p0 = 0;
    // Position des Generators über die Pulse mit Richtung verfolgen
    long before = phys;  (void)before;
    StepEngine::moveRelative(4000);
    for (int k = 0; k < 40 * 80; k++) { tUs += 25; isrFn(); }
    StepEngine::moveRelative(-3000);
    for (int k = 0; k < 40 * 3000; k++) { tUs += 25; isrFn(); }
    CHECK(StepEngine::distanceToGo() == 0, "T0b: Ziel nicht erreicht (Rest %ld)", (long)StepEngine::distanceToGo());
    long e1 = espRisingEdges;
    for (int k = 0; k < 40 * 1000; k++) { tUs += 25; isrFn(); }
    CHECK(espRisingEdges == e1, "T0b: Pendeln nach Zieländerung (%ld Pulse)", espRisingEdges - e1);
    printf("   Pulse gesamt %ld (Hin- und Rückweg)\n", espRisingEdges - e0);
    (void)p0;
  }

  printf("== T1 Leerlauf / Z joggen im Passthrough\n");
  runMs(100);
  moveFluidnc(mm(5)); moveFluidnc(TOP);
  CHECK(st() == "AUS", "T1: Zustand %s", st().c_str());
  CHECK(phys == fnPos, "T1: Passthrough verliert Schritte (%ld vs %ld)", phys, fnPos);

  printf("== T2 Schnitt auf ebenem Blech\n");
  resetWatch();
  startCut(mm(CUT_H_MM));
  CHECK(st() == "AKTIV", "T2: nach Pierce nicht AKTIV, sondern %s", st().c_str());
  runMs(2000);
  CHECK(labs(phys - mm(CUT_H_MM)) < mm(0.4), "T2: Höhe driftet auf ebenem Blech (%ld)", phys);
  endCut(TOP);
  checkHandover("T2");

  printf("== T2b Ruhe: kleine Korrektur, danach darf der Generator nicht pendeln\n");
  startCut(mm(CUT_H_MM));
  plateJump = mm(0.6); runMs(600);              // kleine Korrektur nach oben (+0,6 mm)
  plateJump = mm(0.6); runMs(300);
  { long e0 = espRisingEdges, d0 = espDirChanges; runMs(1000);
    CHECK(espRisingEdges - e0 == 0, "T2b: Generator gibt in Ruhe %ld Schritte aus (Pendeln)", espRisingEdges - e0);
    CHECK(espDirChanges - d0 == 0, "T2b: DIR wechselt in Ruhe %ld-mal", espDirChanges - d0); }
  plateJump = 0; runMs(600);
  endCut(TOP);
  checkHandover("T2b");

  printf("== T3 Blech steigt um 3 mm, M63 im Schnitt, dann Bogen aus\n");
  startCut(mm(CUT_H_MM));
  plateRampPerMs = mm(3.0) / 2000.0;
  runMs(2000); plateRampPerMs = 0; runMs(500);
  CHECK(labs(phys - (long)plateNow() - mm(CUT_H_MM)) < mm(0.4), "T3: THC folgt dem Blech nicht (Abstand %.2f mm)",
        (phys - plateNow()) / gSettings.stepsPerMm);
  CHECK(ThcController::offsetMm() > 2.5f, "T3: Offset nur %.2f mm", ThcController::offsetMm());
  enOn = false; runMs(50);                                          // M63 bei brennendem Bogen (+ Entprellen)
  long beforeHold = phys; resetWatch(); runMs(400);
  CHECK(st() == "HOLD EN", "T3: nach M63 nicht HOLD EN, sondern %s", st().c_str());
  CHECK(W.minPhys >= beforeHold - 2 && W.maxPhys <= beforeHold + 2, "T3: Höhe ändert sich im HOLD (%ld..%ld, vorher %ld)",
        W.minPhys, W.maxPhys, beforeHold);
  long atArcOff = phys;
  arcOn = false; resetWatch(); runMs(500);                         // Bogen aus
  CHECK(W.minPhys >= atArcOff, "T3: Brenner fährt nach Bogen-Aus abwärts (min %ld < %ld)", W.minPhys, atArcOff);
  CHECK(st() == "RUECKZUG", "T3: Zustand nach Bogen-Aus %s", st().c_str());
  resetWatch();
  moveFluidnc(TOP); runMs(300);                                    // Freifahrt: Offset wird verrechnet
  CHECK(W.minPhys >= atArcOff, "T3: Abwärtsbewegung während Freifahrt");
  checkHandover("T3");
  plateBase = 0;

  printf("== T4 Blech sinkt um 2 mm (negativer Offset)\n");
  startCut(mm(CUT_H_MM));
  plateRampPerMs = -mm(2.0) / 2000.0;
  runMs(2000); plateRampPerMs = 0; runMs(500);
  CHECK(ThcController::offsetMm() < -1.5f, "T4: Offset %.2f mm statt ~-2", ThcController::offsetMm());
  enOn = false; runMs(100);
  long lowPos = phys;
  arcOn = false; runMs(400);
  CHECK(phys > lowPos, "T4: negativer Offset wird nach Bogen-Aus nicht sofort nach oben ausgeglichen");
  CHECK(phys == fnPos, "T4: nach Ausgleich physisch %ld != FluidNC %ld", phys, fnPos);
  moveFluidnc(TOP); runMs(200);
  checkHandover("T4");
  plateBase = 0;

  printf("== T5 Bogenabriss ohne M63 bei positivem Offset\n");
  startCut(mm(CUT_H_MM));
  plateRampPerMs = mm(2.0) / 1500.0; runMs(1500); plateRampPerMs = 0; runMs(400);
  atArcOff = phys;
  arcOn = false; resetWatch(); runMs(500);
  CHECK(W.minPhys >= atArcOff, "T5: Abwärtsbewegung nach Bogenabriss");
  enOn = false; runMs(100);
  moveFluidnc(TOP); runMs(300);
  checkHandover("T5");
  plateBase = 0;

  printf("== T6 Rest-Offset, FluidNC fährt erst abwärts, dann neuer Schnitt\n");
  startCut(mm(CUT_H_MM));
  plateRampPerMs = mm(2.0) / 1500.0; runMs(1500); plateRampPerMs = 0; runMs(400);
  enOn = false; runMs(100); arcOn = false; runMs(200);
  CHECK(st() == "RUECKZUG", "T6: Zustand %s", st().c_str());
  moveFluidnc(fnPos - mm(0.5)); runMs(100);                         // Antasten o. ä.
  startCut(fnPos);                                                    // neuer Schnitt an Ort und Stelle
  CHECK(st() == "AKTIV" || st().rfind("HOLD", 0) == 0, "T6: neuer Schnitt nicht aktiv (%s)", st().c_str());
  runMs(1000);
  endCut(TOP + mm(5));
  checkHandover("T6");
  plateBase = 0;

  printf("== T7 PCNT-Grenzwert (32767) wird während des Rückzugs überschritten\n");
  {
    long base = TOP + 32600 - (pcnt[0]);                               // Zählerstand bei Schnitthöhe ~32600
    moveFluidnc(base + mm(2.0));
    plateBase = base + mm(2.0) - mm(CUT_H_MM);
    long cutH = base + mm(2.0);
    (void)cutH;
    startCut(fnPos);
    plateRampPerMs = mm(1.0) / 1000.0; runMs(1000); plateRampPerMs = 0; runMs(300);
    printf("   Zählerstand vor Freifahrt: %d\n", pcnt[0]);
    endCut(fnPos + mm(5));
    printf("   Zählerstand nach Freifahrt: %d\n", pcnt[0]);
    CHECK(!ThcController::muxFault(), "T7: Zählerfehler ausgelöst");
    checkHandover("T7");
    moveFluidnc(TOP); runMs(100);
    CHECK(phys == fnPos, "T7: nach Rückfahrt physisch %ld != FluidNC %ld", phys, fnPos);
    plateBase = 0;
  }

  printf("== T8 Anti-Dive: Spannung springt (Schnittfuge gekreuzt)\n");
  startCut(mm(CUT_H_MM));
  runMs(500);
  long beforeJump = phys;
  resetWatch();
  plateJump = -mm(1.5); runMs(60);
  CHECK(W.sawHoldDive, "T8: Anti-Dive greift nicht");
  CHECK(W.minPhys > beforeJump - mm(0.3), "T8: Brenner taucht beim Spannungssprung (%.2f mm)", (W.minPhys - beforeJump) / gSettings.stepsPerMm);
  plateJump = 0; runMs(500);
  endCut(TOP);
  checkHandover("T8");

  printf("== T9 Corner-Lock: XY-Geschwindigkeit bricht ein\n");
  gSettings.stepsPerMmXY = 80; gSettings.cornerPct = 80;
  startCut(mm(CUT_H_MM));
  xyTicksPerStep = 10;               // 4000 Schritte/s = 50 mm/s
  runMs(500);
  CHECK(st() == "AKTIV", "T9: bei voller Fahrt nicht AKTIV (%s)", st().c_str());
  resetWatch();
  xyTicksPerStep = 25; runMs(200);   // 20 mm/s = 40 %
  CHECK(W.sawHoldCorner, "T9: Corner-Lock greift nicht");
  xyTicksPerStep = 10; runMs(300);
  CHECK(st() == "AKTIV", "T9: nach der Ecke nicht wieder AKTIV (%s)", st().c_str());
  xyTicksPerStep = 0;
  gSettings.stepsPerMmXY = 0;
  endCut(TOP);
  checkHandover("T9");

  printf("== T10 Mux-Rücklesen defekt\n");
  readbackFault = true;
  long togglesBefore = selToggles;
  resetWatch();
  startCut(mm(CUT_H_MM));
  runMs(2000);
  CHECK(ThcController::muxFault(), "T10: Fehler wird nicht erkannt");
  CHECK(!W.sawActive, "T10: THC regelt trotz defektem Mux");
  printf("   Umschaltversuche in 2,7 s: %ld\n", (selToggles - togglesBefore) / 2);
  CHECK((selToggles - togglesBefore) / 2 <= 2, "T10: THC versucht immer wieder umzuschalten (%ld Versuche)",
        (selToggles - togglesBefore) / 2);
  endCut(TOP);
  readbackFault = false;
  CHECK(phys == fnPos, "T10: Z-Position verloren (%ld vs %ld)", phys, fnPos);

  printf("== T11 Fehler bleibt verriegelt bis zur Quittierung\n");
  resetWatch();
  startCut(mm(CUT_H_MM)); runMs(500);
  CHECK(!W.sawActive, "T11: THC startet nach Mux-Fehler ohne Quittierung wieder");
  endCut(TOP);
  ThcController::ackFault();
  CHECK(!ThcController::muxFault(), "T11: Quittierung löscht den Fehler nicht");
  resetWatch();
  startCut(mm(CUT_H_MM)); runMs(300);
  CHECK(W.sawActive, "T11: nach Quittierung kein normaler Betrieb");
  endCut(TOP);
  checkHandover("T11");

  printf("== T12 Grenze nach unten: Blech sackt 5 mm ab, THC folgt höchstens 3 mm\n");
  startCut(mm(CUT_H_MM));
  plateRampPerMs = -mm(5.0) / 2500.0; runMs(2500); plateRampPerMs = 0; runMs(500);
  CHECK(ThcController::offsetMm() >= -gSettings.maxDownMm - 0.01f, "T12: Offset %.2f mm unter der Grenze -%.1f",
        ThcController::offsetMm(), gSettings.maxDownMm);
  CHECK(ThcController::offsetMm() <= -gSettings.maxDownMm + 0.3f, "T12: Grenze wird nicht ausgenutzt (%.2f mm)", ThcController::offsetMm());
  endCut(TOP);
  checkHandover("T12");
  plateBase = 0;

  printf("== Signalqualität über alle Tests\n");
  printf("   kürzester STEP-High %ld µs, kürzester STEP-Low %ld µs\n", minPulseHighUs, minPulseLowUs);
  CHECK(spuriousSteps == 0, "Störflanken beim Umschalten: %ld", spuriousSteps);
  CHECK(dirSetupViolations == 0, "DIR-Setup-Zeit verletzt: %ld mal", dirSetupViolations);
  CHECK(minPulseHighUs >= 25, "STEP-High zu kurz (%ld µs)", minPulseHighUs);
  CHECK(minPulseLowUs >= 25, "STEP-Low zu kurz (%ld µs)", minPulseLowUs);
  CHECK(ThcController::ambiguousSwitches() == 0, "uneindeutige Umschaltungen: %lu", (unsigned long)ThcController::ambiguousSwitches());

  printf("\n%d Prüfungen, %d Fehler\n", checks, failures);
  return failures ? 1 : 0;
}
