// ============================================================
// thc_controller.h — state machine and height control
// ============================================================
#pragma once
#include <Arduino.h>

enum class ThcState : uint8_t {
  PASSTHROUGH,   // THC off, FluidNC drives Z directly (mux = A)
  WAIT_ARC,      // enable set, waiting for Arc-OK
  PIERCE_DELAY,  // Arc-OK present, waiting for pierce/settling time
  ACTIVE,        // height control running (mux = B)
  HOLD,          // mux = B, arc burning, correction frozen (see HoldReason)
  RETRACT        // arc off: unwind offset, then hand over to FluidNC
};

enum class HoldReason : uint8_t {
  NONE,
  ENABLE_OFF,    // M63 during the cut: freeze height, do NOT move back
  DIVE,          // anti-dive (dV/dt)
  CORNER,        // corner lock (XY speed dropped)
  VOLTAGE,       // voltage implausible
  ADC            // ADS1115 does not respond
};

namespace ThcController {

void begin();
void loop200Hz();                 // call every 5 ms

ThcState state();
HoldReason holdReason();
const char* stateName();          // incl. hold reason, e.g. "HOLD EN"; in the device language
float offsetMm();                 // current THC offset [mm]
float xySpeed();                  // measured XY speed [mm/s] (0 without tap)
bool  enableInput();              // debounced enable input
bool  arcOkInput();               // debounced Arc-OK input
bool  muxFault();                 // mux fault (latched until ackFault() or restart)
float lostMm();                   // correction discarded on fault [mm] (re-reference Z!)
void  ackFault();                 // acknowledge fault (operator, button 2 s)
uint32_t ambiguousSwitches();     // switchovers with a step at the moment of switching

}  // namespace ThcController
