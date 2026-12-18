// ============================================================
// step_engine.h — step generator (timer ISR, integer math),
// counting the FluidNC steps via PCNT, and mux switching
// ============================================================
#pragma once
#include <Arduino.h>

namespace StepEngine {

// Initializes timer ISR, PCNT counters and GPIOs. Starts in passthrough.
void begin(float stepsPerMm, float maxSpeedMmS, float accelMmS2);

// Change kinematics at runtime (after a settings change).
// maxSpeed is limited internally to a 20 kHz step rate.
void setKinematics(float stepsPerMm, float maxSpeedMmS, float accelMmS2);

// Switch the multiplexer.
//   OK      = switched
//   BUSY    = not possible right now (FluidNC steps/generator running) — retry later
//   REFUSED = SELECT readback does not match (wire/part defective),
//             mux was reset to FluidNC
// ambiguous becomes true if a FluidNC step arrived exactly at the moment of switching.
enum class Switch : uint8_t { OK, BUSY, REFUSED };
Switch switchToThc(bool& ambiguous);
Switch switchToFluidnc(bool& ambiguous);
void forceFluidnc();             // emergency: to FluidNC without checks
bool muxIsThc();                 // target state according to the firmware
bool muxReadback();              // actual state at the mux (SELECT level)

// Z steps received from FluidNC since the last call (signed,
// +: up). Overflow/limit reset of the PCNT is corrected.
int32_t fetchFluidncDelta();

// X/Y steps since the last call (magnitude, without direction)
void fetchXYDelta(int32_t& dx, int32_t& dy);

// Shift the target position relatively (steps, +: up)
void moveRelative(int32_t steps);

// Current remaining distance of the generator (target - actual) in steps
int32_t distanceToGo();

// Track actual and target position (in passthrough mode)
void syncPosition(int32_t deltaFromFluidnc);

// Stop the generator: target = actual (no further step)
void haltAtCurrent();

}  // namespace StepEngine
