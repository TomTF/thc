// ============================================================
// arc_sensor.h — Lichtbogenspannung über ADS1115 (isoliert) messen
// ============================================================
#pragma once
#include <Arduino.h>

namespace ArcSensor {

bool  begin();               // ADS1115 initialisieren (kontinuierlich, 860 SPS)
void  poll();                // zyklisch aufrufen (>= Regelfrequenz)
float volts();               // gefilterte Lichtbogenspannung [V]
float dvdt();                // Spannungsänderung [V/s] (für Anti-Dive)
bool  healthy();             // ADS1115 antwortet

}  // namespace ArcSensor
