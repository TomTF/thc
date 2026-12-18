// ============================================================
// thc_controller.h — Zustandsmaschine und Höhenregelung
// ============================================================
#pragma once
#include <Arduino.h>

enum class ThcState : uint8_t {
  PASSTHROUGH,   // THC aus, FluidNC steuert Z direkt (Mux = A)
  WAIT_ARC,      // Enable gesetzt, warte auf Arc-OK
  PIERCE_DELAY,  // Arc-OK da, warte Durchstech-/Stabilisierungszeit
  ACTIVE,        // Höhenregelung läuft (Mux = B)
  HOLD,          // Mux = B, Bogen brennt, Korrektur eingefroren (siehe HoldReason)
  RETRACT        // Bogen aus: Offset abbauen, dann Übergabe an FluidNC
};

enum class HoldReason : uint8_t {
  NONE,
  ENABLE_OFF,    // M63 im Schnitt: Höhe einfrieren, NICHT zurückfahren
  DIVE,          // Anti-Dive (dV/dt)
  CORNER,        // Corner-Lock (XY-Geschwindigkeit eingebrochen)
  VOLTAGE,       // Spannung unplausibel
  ADC            // ADS1115 antwortet nicht
};

namespace ThcController {

void begin();
void loop200Hz();                 // alle 5 ms aufrufen

ThcState state();
HoldReason holdReason();
const char* stateName();          // inkl. Hold-Grund, z. B. "HOLD EN"
float offsetMm();                 // aktuelle THC-Auslenkung [mm]
float xySpeed();                  // gemessene XY-Geschwindigkeit [mm/s] (0 ohne Abgriff)
bool  enableInput();              // entprellter Enable-Eingang
bool  arcOkInput();               // entprellter Arc-OK-Eingang
bool  muxFault();                 // Mux-Fehler (verriegelt bis ackFault() oder Neustart)
float lostMm();                   // bei Fehler verworfene Korrektur [mm] (Z neu referenzieren!)
void  ackFault();                 // Fehler quittieren (Bediener, Taster 2 s)
uint32_t ambiguousSwitches();     // Umschaltungen mit Schritt im Umschaltmoment

}  // namespace ThcController
