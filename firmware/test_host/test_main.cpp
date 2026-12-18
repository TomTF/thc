// ============================================================
// PC simulation test for the THC firmware (no device needed)
//
// Compiles the REAL files src/step_engine.cpp and
// src/thc_controller.cpp against emulated ESP32 hardware and
// also simulates: FluidNC (Z steps, PCNT counter with limit reset),
// the 74ACT157 multiplexer, the Z motor (physical position) and a
// sheet whose height changes (arc voltage ~ distance).
//
// Build + run (MinGW/GCC):  see run_tests.sh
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
#include "texts.h"

ThcSettings gSettings;
SerialMock Serial;
GpioDev GPIO;

// ------------------------------------------------------------ Simulation state
static uint64_t tUs = 0;
static uint32_t gpioOut = 0;
static bool enOn = false, arcOn = false, fnDirLevel = DIR_UP_LEVEL, readbackFault = false;
static int16_t pcnt[3] = {0, 0, 0};
static long phys = 0;          // physical Z position (steps, + = up)
static long fnPos = 0;         // Z position according to FluidNC
static long fnTarget = 0;
static int fnTicksPerStep = 4; // 10 000 steps/s = 25 mm/s
static int fnPhase = 0;
static int xyTicksPerStep = 0; // 0 = no XY motion
static int xyPhase = 0;
static void (*isrFn)() = nullptr;
static hw_timer_t timerObj;

// Sheet: height in steps
static double plateBase = 0, plateRampPerMs = 0, plateJump = 0;
static double plateNow() { return plateBase + plateJump; }

// Measured quantities
static long espRisingEdges = 0, espDirChanges = 0;
static long spuriousSteps = 0, dirSetupViolations = 0, selToggles = 0;
static uint64_t lastEffDirChangeUs = 0, espStepRiseUs = 0, espStepFallUs = 0;
static long minPulseHighUs = 1000000, minPulseLowUs = 1000000;
static int failures = 0, checks = 0;

#define CHECK(cond, ...) do { checks++; if (!(cond)) { failures++; printf("  FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

// ------------------------------------------------------------ Arduino stand-in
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
  if (!effStepO && effStepN) {                  // rising edge at the driver
    if (selO != selN) spuriousSteps++;           // caused by switching
    if (tUs - lastEffDirChangeUs < 20) dirSetupViolations++;
    phys += (effDirN == DIR_UP_LEVEL) ? 1 : -1;
  }
  // Pulse widths of the ESP32 generator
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
    case PIN_THC_ENABLE:   return enOn ? LOW : HIGH;     // optocoupler pulls to GND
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

// ------------------------------------------------------------ PCNT stand-in (hardware behavior)
esp_err_t pcnt_unit_config(const pcnt_config_t*) { return 0; }
esp_err_t pcnt_set_filter_value(pcnt_unit_t, uint16_t) { return 0; }
esp_err_t pcnt_filter_enable(pcnt_unit_t) { return 0; }
esp_err_t pcnt_counter_pause(pcnt_unit_t) { return 0; }
esp_err_t pcnt_counter_clear(pcnt_unit_t u) { pcnt[u] = 0; return 0; }
esp_err_t pcnt_counter_resume(pcnt_unit_t) { return 0; }
esp_err_t pcnt_get_counter_value(pcnt_unit_t u, int16_t* v) { *v = pcnt[u]; return 0; }
static void pcntCount(int u, int d) {
  int v = pcnt[u] + d;
  if (v >= 32767 || v <= -32768) v = 0;          // ESP32: reset to 0 at h_lim/l_lim
  pcnt[u] = (int16_t)v;
}

// ------------------------------------------------------------ Arc sensor (stand-in)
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

// ------------------------------------------------------------ FluidNC + time step
static bool fnPendingDir = false;
static void fluidncTick() {
  if (xyTicksPerStep && ++xyPhase >= xyTicksPerStep) { xyPhase = 0; pcntCount(1, 1); }
  if (fnPos == fnTarget) return;
  int d = fnTarget > fnPos ? 1 : -1;
  bool lvl = (d > 0) == DIR_UP_LEVEL;
  if (lvl != fnDirLevel) {                      // set DIR, step only in the next tick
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

struct Watch { long minPhys = 0x7fffffffL, maxPhys = -0x7fffffffL; bool sawHoldDive = false, sawHoldCorner = false, sawActive = false;
               std::string diveDe, diveEn, cornerDe, cornerEn; };
static std::string stEn();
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
      const ThcState s = ThcController::state();
      const HoldReason r = ThcController::holdReason();
      if (s == ThcState::HOLD && r == HoldReason::DIVE && !W.sawHoldDive) {
        W.sawHoldDive = true; W.diveDe = ThcController::stateName(); W.diveEn = stEn();
      }
      if (s == ThcState::HOLD && r == HoldReason::CORNER && !W.sawHoldCorner) {
        W.sawHoldCorner = true; W.cornerDe = ThcController::stateName(); W.cornerEn = stEn();
      }
      if (s == ThcState::ACTIVE) W.sawActive = true;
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
// State name as shown on the OLED. The checks below use the German names;
// stEn() reads the same state in English.
static std::string st() { return ThcController::stateName(); }
static std::string stEn() {
  Texts::setLang(Lang::EN);
  std::string s = ThcController::stateName();
  Texts::setLang(Lang::DE);
  return s;
}

// Start a cut: Z to cut height, arc on, M62, wait until AKTIV
static void startCut(long cutHeightAbs) {
  moveFluidnc(cutHeightAbs);
  runMs(30);
  arcOn = true;  runMs(100);
  enOn = true;   runMs(700);
}
// End a cut: M63, arc off, retract upward
static void endCut(long upAbs) {
  enOn = false;  runMs(100);
  arcOn = false; runMs(200);
  moveFluidnc(upAbs);
  runMs(200);
}
static void checkHandover(const char* name) {
  CHECK(st() == "AUS", "%s: state at the end '%s' instead of AUS", name, st().c_str());
  CHECK(!bit(gpioOut, PIN_MUX_SELECT), "%s: mux is not on FluidNC at the end", name);
  CHECK(phys == fnPos, "%s: Z position lost: physical %ld, FluidNC %ld (difference %ld steps)", name, phys, fnPos, phys - fnPos);
}

int main() {
  Texts::setLang(Lang::DE);
  gSettings = ThcSettings();
  float v = gSettings.zRapid > gSettings.maxSpeed ? gSettings.zRapid : gSettings.maxSpeed;
  StepEngine::begin(gSettings.stepsPerMm, v, gSettings.accel);
  ThcController::begin();
  const long TOP = mm(15.0);
  phys = fnPos = fnTarget = TOP;
  plateBase = 0;

  printf("== T0 step generator alone: 1 / 400 / 4000 / -4000 steps, then idle\n");
  for (long n : {1L, 400L, 4000L, -4000L, -1L}) {
    long e0 = espRisingEdges, d0 = espDirChanges;
    StepEngine::moveRelative((int32_t)n);
    for (int k = 0; k < 40 * 3000; k++) { tUs += 25; isrFn(); }       // 3 s ISR only
    long steps = espRisingEdges - e0;
    CHECK(StepEngine::distanceToGo() == 0, "T0: %ld steps not reached (remaining %ld)", n, (long)StepEngine::distanceToGo());
    CHECK(steps == labs(n), "T0: for %ld steps, %ld pulses were output (overshoot/oscillation)", n, steps);
    long e1 = espRisingEdges;
    for (int k = 0; k < 40 * 1000; k++) { tUs += 25; isrFn(); }
    CHECK(espRisingEdges == e1, "T0: after %ld steps another %ld pulses while idle", n, espRisingEdges - e1);
    printf("   %6ld steps -> %ld pulses, %ld DIR changes\n", n, steps, espDirChanges - d0);
  }

  printf("== T0b target change while moving (+4000, after 80 ms -3000)\n");
  {
    long e0 = espRisingEdges;
    long p0 = 0;
    // Track the generator position via the pulses with direction
    long before = phys;  (void)before;
    StepEngine::moveRelative(4000);
    for (int k = 0; k < 40 * 80; k++) { tUs += 25; isrFn(); }
    StepEngine::moveRelative(-3000);
    for (int k = 0; k < 40 * 3000; k++) { tUs += 25; isrFn(); }
    CHECK(StepEngine::distanceToGo() == 0, "T0b: target not reached (remaining %ld)", (long)StepEngine::distanceToGo());
    long e1 = espRisingEdges;
    for (int k = 0; k < 40 * 1000; k++) { tUs += 25; isrFn(); }
    CHECK(espRisingEdges == e1, "T0b: oscillation after target change (%ld pulses)", espRisingEdges - e1);
    printf("   pulses total %ld (out and back)\n", espRisingEdges - e0);
    (void)p0;
  }

  printf("== T1 idle / jog Z in passthrough\n");
  runMs(100);
  moveFluidnc(mm(5)); moveFluidnc(TOP);
  CHECK(st() == "AUS", "T1: state %s", st().c_str());
  CHECK(stEn() == "OFF", "T1: English state %s", stEn().c_str());
  CHECK(phys == fnPos, "T1: passthrough loses steps (%ld vs %ld)", phys, fnPos);

  printf("== T2 cut on a flat sheet\n");
  resetWatch();
  startCut(mm(CUT_H_MM));
  CHECK(st() == "AKTIV", "T2: not AKTIV after pierce, but %s", st().c_str());
  CHECK(stEn() == "ACTIVE", "T2: English state %s instead of ACTIVE", stEn().c_str());
  runMs(2000);
  CHECK(labs(phys - mm(CUT_H_MM)) < mm(0.4), "T2: height drifts on a flat sheet (%ld)", phys);
  endCut(TOP);
  checkHandover("T2");

  printf("== T2b idle: small correction, afterwards the generator must not oscillate\n");
  startCut(mm(CUT_H_MM));
  plateJump = mm(0.6); runMs(600);              // small upward correction (+0.6 mm)
  plateJump = mm(0.6); runMs(300);
  { long e0 = espRisingEdges, d0 = espDirChanges; runMs(1000);
    CHECK(espRisingEdges - e0 == 0, "T2b: generator outputs %ld steps while idle (oscillation)", espRisingEdges - e0);
    CHECK(espDirChanges - d0 == 0, "T2b: DIR changes %ld times while idle", espDirChanges - d0); }
  plateJump = 0; runMs(600);
  endCut(TOP);
  checkHandover("T2b");

  printf("== T3 sheet rises by 3 mm, M63 during the cut, then arc off\n");
  startCut(mm(CUT_H_MM));
  plateRampPerMs = mm(3.0) / 2000.0;
  runMs(2000); plateRampPerMs = 0; runMs(500);
  CHECK(labs(phys - (long)plateNow() - mm(CUT_H_MM)) < mm(0.4), "T3: THC does not follow the sheet (distance %.2f mm)",
        (phys - plateNow()) / gSettings.stepsPerMm);
  CHECK(ThcController::offsetMm() > 2.5f, "T3: offset only %.2f mm", ThcController::offsetMm());
  enOn = false; runMs(50);                                          // M63 with the arc burning (+ debounce)
  long beforeHold = phys; resetWatch(); runMs(400);
  CHECK(st() == "HOLD EN", "T3: not HOLD EN after M63, but %s", st().c_str());
  CHECK(stEn() == "HOLD EN", "T3: English state %s instead of HOLD EN", stEn().c_str());
  CHECK(W.minPhys >= beforeHold - 2 && W.maxPhys <= beforeHold + 2, "T3: height changes in HOLD (%ld..%ld, before %ld)",
        W.minPhys, W.maxPhys, beforeHold);
  long atArcOff = phys;
  arcOn = false; resetWatch(); runMs(500);                         // arc off
  CHECK(W.minPhys >= atArcOff, "T3: torch moves down after arc off (min %ld < %ld)", W.minPhys, atArcOff);
  CHECK(st() == "RUECKZUG", "T3: state after arc off %s", st().c_str());
  CHECK(stEn() == "RETRACT", "T3: English state after arc off %s", stEn().c_str());
  resetWatch();
  moveFluidnc(TOP); runMs(300);                                    // retract: offset is accounted for
  CHECK(W.minPhys >= atArcOff, "T3: downward move during retract");
  checkHandover("T3");
  plateBase = 0;

  printf("== T4 sheet drops by 2 mm (negative offset)\n");
  startCut(mm(CUT_H_MM));
  plateRampPerMs = -mm(2.0) / 2000.0;
  runMs(2000); plateRampPerMs = 0; runMs(500);
  CHECK(ThcController::offsetMm() < -1.5f, "T4: offset %.2f mm instead of ~-2", ThcController::offsetMm());
  enOn = false; runMs(100);
  long lowPos = phys;
  arcOn = false; runMs(400);
  CHECK(phys > lowPos, "T4: negative offset is not compensated upward immediately after arc off");
  CHECK(phys == fnPos, "T4: after compensation physical %ld != FluidNC %ld", phys, fnPos);
  moveFluidnc(TOP); runMs(200);
  checkHandover("T4");
  plateBase = 0;

  printf("== T5 arc loss without M63 with positive offset\n");
  startCut(mm(CUT_H_MM));
  plateRampPerMs = mm(2.0) / 1500.0; runMs(1500); plateRampPerMs = 0; runMs(400);
  atArcOff = phys;
  arcOn = false; resetWatch(); runMs(500);
  CHECK(W.minPhys >= atArcOff, "T5: downward move after arc loss");
  enOn = false; runMs(100);
  moveFluidnc(TOP); runMs(300);
  checkHandover("T5");
  plateBase = 0;

  printf("== T6 residual offset, FluidNC first moves down, then a new cut\n");
  startCut(mm(CUT_H_MM));
  plateRampPerMs = mm(2.0) / 1500.0; runMs(1500); plateRampPerMs = 0; runMs(400);
  enOn = false; runMs(100); arcOn = false; runMs(200);
  CHECK(st() == "RUECKZUG", "T6: state %s", st().c_str());
  moveFluidnc(fnPos - mm(0.5)); runMs(100);                         // probing or similar
  startCut(fnPos);                                                    // new cut right here
  CHECK(st() == "AKTIV" || st().rfind("HOLD", 0) == 0, "T6: new cut not active (%s)", st().c_str());
  runMs(1000);
  endCut(TOP + mm(5));
  checkHandover("T6");
  plateBase = 0;

  printf("== T7 PCNT limit (32767) is exceeded during the retract\n");
  {
    long base = TOP + 32600 - (pcnt[0]);                               // counter value at cut height ~32600
    moveFluidnc(base + mm(2.0));
    plateBase = base + mm(2.0) - mm(CUT_H_MM);
    long cutH = base + mm(2.0);
    (void)cutH;
    startCut(fnPos);
    plateRampPerMs = mm(1.0) / 1000.0; runMs(1000); plateRampPerMs = 0; runMs(300);
    printf("   counter before retract: %d\n", pcnt[0]);
    endCut(fnPos + mm(5));
    printf("   counter after retract: %d\n", pcnt[0]);
    CHECK(!ThcController::muxFault(), "T7: counter fault triggered");
    checkHandover("T7");
    moveFluidnc(TOP); runMs(100);
    CHECK(phys == fnPos, "T7: after moving back physical %ld != FluidNC %ld", phys, fnPos);
    plateBase = 0;
  }

  printf("== T8 anti-dive: voltage jumps (kerf crossed)\n");
  startCut(mm(CUT_H_MM));
  runMs(500);
  long beforeJump = phys;
  resetWatch();
  plateJump = -mm(1.5); runMs(60);
  CHECK(W.sawHoldDive, "T8: anti-dive does not engage");
  CHECK(W.diveDe == "HOLD DIVE" && W.diveEn == "HOLD DIVE", "T8: state names %s / %s", W.diveDe.c_str(), W.diveEn.c_str());
  CHECK(W.minPhys > beforeJump - mm(0.3), "T8: torch dives on the voltage jump (%.2f mm)", (W.minPhys - beforeJump) / gSettings.stepsPerMm);
  plateJump = 0; runMs(500);
  endCut(TOP);
  checkHandover("T8");

  printf("== T9 corner lock: XY speed drops\n");
  gSettings.stepsPerMmXY = 80; gSettings.cornerPct = 80;
  startCut(mm(CUT_H_MM));
  xyTicksPerStep = 10;               // 4000 steps/s = 50 mm/s
  runMs(500);
  CHECK(st() == "AKTIV", "T9: not AKTIV at full speed (%s)", st().c_str());
  resetWatch();
  xyTicksPerStep = 25; runMs(200);   // 20 mm/s = 40 %
  CHECK(W.sawHoldCorner, "T9: corner lock does not engage");
  CHECK(W.cornerDe == "HOLD ECKE" && W.cornerEn == "HOLD CORNER", "T9: state names %s / %s", W.cornerDe.c_str(), W.cornerEn.c_str());
  xyTicksPerStep = 10; runMs(300);
  CHECK(st() == "AKTIV", "T9: not AKTIV again after the corner (%s)", st().c_str());
  xyTicksPerStep = 0;
  gSettings.stepsPerMmXY = 0;
  endCut(TOP);
  checkHandover("T9");

  printf("== T10 mux readback defective\n");
  readbackFault = true;
  long togglesBefore = selToggles;
  resetWatch();
  startCut(mm(CUT_H_MM));
  runMs(2000);
  CHECK(ThcController::muxFault(), "T10: fault is not detected");
  CHECK(!W.sawActive, "T10: THC controls despite defective mux");
  printf("   switching attempts in 2.7 s: %ld\n", (selToggles - togglesBefore) / 2);
  CHECK((selToggles - togglesBefore) / 2 <= 2, "T10: THC keeps trying to switch (%ld attempts)",
        (selToggles - togglesBefore) / 2);
  endCut(TOP);
  readbackFault = false;
  CHECK(phys == fnPos, "T10: Z position lost (%ld vs %ld)", phys, fnPos);

  printf("== T11 fault stays latched until acknowledged\n");
  resetWatch();
  startCut(mm(CUT_H_MM)); runMs(500);
  CHECK(!W.sawActive, "T11: THC restarts after mux fault without acknowledgement");
  endCut(TOP);
  ThcController::ackFault();
  CHECK(!ThcController::muxFault(), "T11: acknowledgement does not clear the fault");
  resetWatch();
  startCut(mm(CUT_H_MM)); runMs(300);
  CHECK(W.sawActive, "T11: no normal operation after acknowledgement");
  endCut(TOP);
  checkHandover("T11");

  printf("== T12 downward limit: sheet sags 5 mm, THC follows at most 3 mm\n");
  startCut(mm(CUT_H_MM));
  plateRampPerMs = -mm(5.0) / 2500.0; runMs(2500); plateRampPerMs = 0; runMs(500);
  CHECK(ThcController::offsetMm() >= -gSettings.maxDownMm - 0.01f, "T12: offset %.2f mm below the limit -%.1f",
        ThcController::offsetMm(), gSettings.maxDownMm);
  CHECK(ThcController::offsetMm() <= -gSettings.maxDownMm + 0.3f, "T12: limit is not used (%.2f mm)", ThcController::offsetMm());
  endCut(TOP);
  checkHandover("T12");
  plateBase = 0;

  printf("== Signal quality across all tests\n");
  printf("   shortest STEP high %ld µs, shortest STEP low %ld µs\n", minPulseHighUs, minPulseLowUs);
  CHECK(spuriousSteps == 0, "spurious edges when switching: %ld", spuriousSteps);
  CHECK(dirSetupViolations == 0, "DIR setup time violated: %ld times", dirSetupViolations);
  CHECK(minPulseHighUs >= 25, "STEP high too short (%ld µs)", minPulseHighUs);
  CHECK(minPulseLowUs >= 25, "STEP low too short (%ld µs)", minPulseLowUs);
  CHECK(ThcController::ambiguousSwitches() == 0, "ambiguous switchovers: %lu", (unsigned long)ThcController::ambiguousSwitches());

  printf("\n%d checks, %d failures\n", checks, failures);
  return failures ? 1 : 0;
}
