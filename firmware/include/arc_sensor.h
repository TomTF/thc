// ============================================================
// arc_sensor.h — measure arc voltage via ADS1115 (isolated)
// ============================================================
#pragma once
#include <Arduino.h>

namespace ArcSensor {

bool  begin();               // initialize ADS1115 (continuous, 860 SPS)
void  poll();                // call cyclically (>= control loop rate)
float volts();               // filtered arc voltage [V]
float dvdt();                // voltage change [V/s] (for anti-dive)
bool  healthy();             // ADS1115 responds

}  // namespace ArcSensor
