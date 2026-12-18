// ============================================================
// step_engine.cpp
// - 40 kHz timer ISR generates step/dir with an acceleration ramp
//   (pure integer math, Q28 fixed point — no float in the ISR!)
// - PCNT counts the FluidNC steps (Z with direction, X/Y magnitude)
// - Mux switching with an idle check and readback of the SELECT level
//
// Note on PCNT: the counter jumps back to 0 when it reaches h_lim/l_lim
// (no 16-bit wrap!). unwrap() corrects that. Precondition:
// fewer than 16384 steps between two reads (at a 5 ms cycle
// that is > 3 MHz step rate — not critical).
// ============================================================
#include "step_engine.h"
#include "thc_config.h"
#include "driver/pcnt.h"

namespace StepEngine {

static hw_timer_t* sTimer = nullptr;
static portMUX_TYPE sMux = portMUX_INITIALIZER_UNLOCKED;

// Q28 fixed point: 1.0 step/tick == (1 << 28) — fine enough even for small accelerations
static constexpr int32_t Q = 28;
static constexpr int32_t ONE = 1L << Q;
// Max. 0.5 step/tick: pulse 1 tick high + at least 1 tick low (20 kHz)
static constexpr int32_t VMAX_LIMIT_Q = ONE / 2;

static constexpr pcnt_unit_t UNIT_Z = PCNT_UNIT_0;
static constexpr pcnt_unit_t UNIT_X = PCNT_UNIT_1;
static constexpr pcnt_unit_t UNIT_Y = PCNT_UNIT_2;
static constexpr int16_t PCNT_H_LIM = 32767;
static constexpr int16_t PCNT_L_LIM = -32768;

// State used by the ISR (32 bit = atomic; access under sMux)
static volatile int32_t sTargetPos = 0;   // steps
static volatile int32_t sCurPos    = 0;   // steps
static volatile int32_t sVelQ      = 0;   // steps/tick, Q28
static volatile int32_t sVmaxQ     = 0;   // steps/tick, Q28
static volatile int32_t sAccQ      = 0;   // steps/tick^2, Q28
static volatile int32_t sPhaseQ    = 0;   // Q28 phase accumulator
static volatile bool    sPulseHigh = false;
static volatile bool    sLastDirUp = true;
static volatile bool    sMuxThc    = false;

static int16_t sZLast = 0, sXLast = 0, sYLast = 0;

// ---------- PCNT ----------
static void pcntUnit(pcnt_unit_t unit, int pulsePin, int ctrlPin) {
  pcnt_config_t cfg = {};
  cfg.pulse_gpio_num = pulsePin;
  cfg.ctrl_gpio_num  = ctrlPin;
  cfg.channel        = PCNT_CHANNEL_0;
  cfg.unit           = unit;
  cfg.pos_mode       = PCNT_COUNT_INC;   // rising edge counts
  cfg.neg_mode       = PCNT_COUNT_DIS;
  if (ctrlPin == PCNT_PIN_NOT_USED) {
    cfg.hctrl_mode = PCNT_MODE_KEEP;
    cfg.lctrl_mode = PCNT_MODE_KEEP;
  } else if (DIR_UP_LEVEL) {
    cfg.hctrl_mode = PCNT_MODE_KEEP;     // DIR high  -> +1 (up)
    cfg.lctrl_mode = PCNT_MODE_REVERSE;  // DIR low   -> -1 (down)
  } else {
    cfg.hctrl_mode = PCNT_MODE_REVERSE;
    cfg.lctrl_mode = PCNT_MODE_KEEP;
  }
  cfg.counter_h_lim = PCNT_H_LIM;
  cfg.counter_l_lim = PCNT_L_LIM;
  pcnt_unit_config(&cfg);
  pcnt_set_filter_value(unit, 100);  // ~1.25 µs glitch filter
  pcnt_filter_enable(unit);
  pcnt_counter_pause(unit);
  pcnt_counter_clear(unit);
  pcnt_counter_resume(unit);
}

static inline int16_t pcntRead(pcnt_unit_t unit) {
  int16_t v = 0;
  pcnt_get_counter_value(unit, &v);
  return v;
}

// Delta with correction of the limit reset (h_lim/l_lim -> 0)
static int32_t unwrap(int16_t now, int16_t& last) {
  int32_t d = (int32_t)now - (int32_t)last;
  last = now;
  if (d < -16384)      d += PCNT_H_LIM;   // h_lim reached, jumped to 0
  else if (d > 16384)  d += PCNT_L_LIM;   // l_lim reached, jumped to 0
  return d;
}

int32_t fetchFluidncDelta() { return unwrap(pcntRead(UNIT_Z), sZLast); }

void fetchXYDelta(int32_t& dx, int32_t& dy) {
  dx = unwrap(pcntRead(UNIT_X), sXLast);
  dy = unwrap(pcntRead(UNIT_Y), sYLast);
}

// ---------- Step generator ISR ----------
static void IRAM_ATTR onTick() {
  portENTER_CRITICAL_ISR(&sMux);

  // End the running pulse (pulse width = 1 tick = 25 µs). Do not start a new
  // pulse in this tick: at least 1 tick of low time.
  bool lowGuard = false;
  if (sPulseHigh) {
    GPIO.out_w1tc = (1UL << PIN_ZSTEP_OUT);
    sPulseHigh = false;
    lowGuard = true;
  }

  int32_t err = sTargetPos - sCurPos;
  int32_t vel = sVelQ;

  if (err == 0 && vel == 0) { sPhaseQ = 0; portEXIT_CRITICAL_ISR(&sMux); return; }

  // Braking distance in whole steps: v^2 / (2a)  (v,a in Q28)
  int64_t v = (int64_t)(vel < 0 ? -vel : vel);
  int64_t stopDist = (sAccQ > 0) ? (v * v) / ((int64_t)2 * sAccQ * ONE) : 0;

  // Target reached and braking distance < 1 step: stop immediately. Without this
  // line the residual speed keeps adding up, the generator outputs one step too
  // many, reverses, and keeps oscillating around the target.
  if (err == 0 && stopDist == 0) { sVelQ = 0; sPhaseQ = 0; portEXIT_CRITICAL_ISR(&sMux); return; }

  int32_t want = (err > 0) ? 1 : (err < 0 ? -1 : 0);

  if (want > 0) {
    if (vel < 0)                       vel += sAccQ;            // decelerate first
    else if (stopDist >= err)          vel -= sAccQ;            // brake in time
    else                               vel += sAccQ;            // accelerate
  } else if (want < 0) {
    if (vel > 0)                       vel -= sAccQ;
    else if (stopDist >= -err)         vel += sAccQ;
    else                               vel -= sAccQ;
  } else {
    if (vel > 0) { vel -= sAccQ; if (vel < 0) vel = 0; }
    else         { vel += sAccQ; if (vel > 0) vel = 0; }
  }

  if (vel >  sVmaxQ) vel =  sVmaxQ;
  if (vel < -sVmaxQ) vel = -sVmaxQ;

  // Force creep speed so the last increment is reached
  if (vel == 0 && want != 0) vel = want * (sAccQ > 0 ? sAccQ : 1);

  sVelQ = vel;
  sPhaseQ += vel;

  bool stepUp = false, stepDown = false;
  if (sPhaseQ >= ONE)       { sPhaseQ -= ONE; stepUp = true; }
  else if (sPhaseQ <= -ONE) { sPhaseQ += ONE; stepDown = true; }

  if (stepUp || stepDown) {
    bool dirUp = stepUp;
    bool dirLevel = DIR_UP_LEVEL ? dirUp : !dirUp;
    if (lowGuard) {
      sPhaseQ += dirUp ? ONE : -ONE;  // output the step in the next tick
    } else if (dirUp != sLastDirUp) {
      // Direction change: set DIR now, step only in the next tick
      if (dirLevel) GPIO.out_w1ts = (1UL << PIN_ZDIR_OUT);
      else          GPIO.out_w1tc = (1UL << PIN_ZDIR_OUT);
      sLastDirUp = dirUp;
      sPhaseQ += dirUp ? ONE : -ONE;  // defer the step
    } else {
      GPIO.out_w1ts = (1UL << PIN_ZSTEP_OUT);
      sPulseHigh = true;
      sCurPos += dirUp ? 1 : -1;
    }
  }
  portEXIT_CRITICAL_ISR(&sMux);
}

// ---------- API ----------
void setKinematics(float stepsPerMm, float maxSpeedMmS, float accelMmS2) {
  float vmaxStepsTick = maxSpeedMmS * stepsPerMm / (float)STEPGEN_TICK_HZ;
  float accStepsTick2 = accelMmS2 * stepsPerMm /
                        ((float)STEPGEN_TICK_HZ * (float)STEPGEN_TICK_HZ);
  if (vmaxStepsTick > 0.5f) vmaxStepsTick = 0.5f;          // limit before the cast (no overflow)
  int32_t vmaxQ = (int32_t)(vmaxStepsTick * ONE);
  int32_t accQ  = (int32_t)(accStepsTick2 * ONE);
  if (vmaxQ > VMAX_LIMIT_Q) vmaxQ = VMAX_LIMIT_Q;
  if (vmaxQ < 1) vmaxQ = 1;
  if (accQ  < 1) accQ  = 1;
  portENTER_CRITICAL(&sMux);
  sVmaxQ = vmaxQ;
  sAccQ  = accQ;
  portEXIT_CRITICAL(&sMux);
}

void begin(float stepsPerMm, float maxSpeedMmS, float accelMmS2) {
  pinMode(PIN_MUX_SELECT, OUTPUT);   digitalWrite(PIN_MUX_SELECT, LOW);  // Passthrough
  pinMode(PIN_MUX_READBACK, INPUT);
  pinMode(PIN_ZSTEP_OUT, OUTPUT);    digitalWrite(PIN_ZSTEP_OUT, LOW);
  pinMode(PIN_ZDIR_OUT,  OUTPUT);    digitalWrite(PIN_ZDIR_OUT, DIR_UP_LEVEL ? HIGH : LOW);
  sLastDirUp = true;
  pinMode(PIN_ZSTEP_IN, INPUT);
  pinMode(PIN_ZDIR_IN,  INPUT);
  pinMode(PIN_XSTEP_IN, INPUT);
  pinMode(PIN_YSTEP_IN, INPUT);

  pcntUnit(UNIT_Z, PIN_ZSTEP_IN, PIN_ZDIR_IN);
  pcntUnit(UNIT_X, PIN_XSTEP_IN, PCNT_PIN_NOT_USED);
  pcntUnit(UNIT_Y, PIN_YSTEP_IN, PCNT_PIN_NOT_USED);
  sZLast = sXLast = sYLast = 0;

  setKinematics(stepsPerMm, maxSpeedMmS, accelMmS2);

  // 40 kHz timer: 80 MHz / 80 = 1 MHz, alarm every 25 µs
  sTimer = timerBegin(0, 80, true);
  timerAttachInterrupt(sTimer, &onTick, true);
  timerAlarmWrite(sTimer, 1000000UL / STEPGEN_TICK_HZ, true);
  timerAlarmEnable(sTimer);
}

bool muxReadback() { return digitalRead(PIN_MUX_READBACK) == HIGH; }
bool muxIsThc()    { return sMuxThc; }

void forceFluidnc() {
  GPIO.out_w1tc = (1UL << PIN_MUX_SELECT);
  portENTER_CRITICAL(&sMux);
  sMuxThc = false;
  sTargetPos = sCurPos;
  sVelQ = 0; sPhaseQ = 0;
  portEXIT_CRITICAL(&sMux);
}

Switch switchToThc(bool& ambiguous) {
  ambiguous = false;
  int16_t c1 = pcntRead(UNIT_Z);
  if (c1 != sZLast) return Switch::BUSY;          // FluidNC steps not fetched yet

  // Set ESP DIR to the current FluidNC DIR level: that way the driver sees no
  // direction change without setup time when switching.
  bool fnDirLevel = digitalRead(PIN_ZDIR_IN) == HIGH;
  portENTER_CRITICAL(&sMux);
  if (fnDirLevel) GPIO.out_w1ts = (1UL << PIN_ZDIR_OUT);
  else            GPIO.out_w1tc = (1UL << PIN_ZDIR_OUT);
  sLastDirUp = (fnDirLevel == DIR_UP_LEVEL);
  sTargetPos = sCurPos; sVelQ = 0; sPhaseQ = 0;
  GPIO.out_w1ts = (1UL << PIN_MUX_SELECT);
  sMuxThc = true;
  portEXIT_CRITICAL(&sMux);

  int16_t c2 = pcntRead(UNIT_Z);
  ambiguous = (c2 != c1);
  delayMicroseconds(5);
  if (!muxReadback()) { forceFluidnc(); return Switch::REFUSED; }
  return Switch::OK;
}

Switch switchToFluidnc(bool& ambiguous) {
  ambiguous = false;
  int16_t c1 = pcntRead(UNIT_Z);
  if (c1 != sZLast) return Switch::BUSY;          // FluidNC steps not fetched yet
  portENTER_CRITICAL(&sMux);
  bool idle = (sTargetPos == sCurPos) && !sPulseHigh;
  if (idle) {
    GPIO.out_w1tc = (1UL << PIN_MUX_SELECT);
    sMuxThc = false;
    sVelQ = 0; sPhaseQ = 0;
  }
  portEXIT_CRITICAL(&sMux);
  if (!idle) return Switch::BUSY;
  int16_t c2 = pcntRead(UNIT_Z);
  ambiguous = (c2 != c1);
  return Switch::OK;
}

void moveRelative(int32_t steps) {
  portENTER_CRITICAL(&sMux);
  sTargetPos += steps;
  portEXIT_CRITICAL(&sMux);
}

int32_t distanceToGo() {
  portENTER_CRITICAL(&sMux);
  int32_t d = sTargetPos - sCurPos;
  portEXIT_CRITICAL(&sMux);
  return d;
}

void syncPosition(int32_t deltaFromFluidnc) {
  // In passthrough, FluidNC pulses move the axis directly through the mux;
  // actual and target position only follow along so everything stays consistent.
  portENTER_CRITICAL(&sMux);
  sCurPos    += deltaFromFluidnc;
  sTargetPos  = sCurPos;
  sVelQ = 0; sPhaseQ = 0;
  portEXIT_CRITICAL(&sMux);
}

void haltAtCurrent() {
  portENTER_CRITICAL(&sMux);
  sTargetPos = sCurPos;
  portEXIT_CRITICAL(&sMux);
}

}  // namespace StepEngine
