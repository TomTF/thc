// ============================================================
// step_engine.h — Schrittgenerator (Timer-ISR, Integer-Mathematik),
// Mitzählen der FluidNC-Schritte über PCNT und Mux-Umschaltung
// ============================================================
#pragma once
#include <Arduino.h>

namespace StepEngine {

// Initialisiert Timer-ISR, PCNT-Zähler und GPIOs. Startet im Passthrough.
void begin(float stepsPerMm, float maxSpeedMmS, float accelMmS2);

// Kinematik zur Laufzeit ändern (nach Settings-Änderung).
// maxSpeed wird intern auf 20 kHz Schrittrate begrenzt.
void setKinematics(float stepsPerMm, float maxSpeedMmS, float accelMmS2);

// Multiplexer umschalten.
//   OK      = umgeschaltet
//   BUSY    = jetzt nicht möglich (FluidNC-Schritte/Generator läuft) — später erneut
//   REFUSED = SELECT-Rücklesen passt nicht (Leitung/Bauteil defekt),
//             Mux wurde auf FluidNC zurückgesetzt
// ambiguous wird true, wenn genau im Umschaltmoment ein FluidNC-Schritt kam.
enum class Switch : uint8_t { OK, BUSY, REFUSED };
Switch switchToThc(bool& ambiguous);
Switch switchToFluidnc(bool& ambiguous);
void forceFluidnc();             // Notfall: ohne Prüfung auf FluidNC
bool muxIsThc();                 // Soll-Zustand laut Firmware
bool muxReadback();              // Ist-Zustand am Mux (SELECT-Pegel)

// Von FluidNC seit letztem Aufruf empfangene Z-Schritte (vorzeichenbehaftet,
// +: nach oben). Überlauf-/Grenzwert-Reset des PCNT wird korrigiert.
int32_t fetchFluidncDelta();

// X-/Y-Schritte seit letztem Aufruf (Betrag, ohne Richtung)
void fetchXYDelta(int32_t& dx, int32_t& dy);

// Zielposition relativ verschieben (Schritte, +: nach oben)
void moveRelative(int32_t steps);

// Aktuelle Regelabweichung des Generators (Ziel - Ist) in Schritten
int32_t distanceToGo();

// Ist- und Zielposition mitführen (im Passthrough-Betrieb)
void syncPosition(int32_t deltaFromFluidnc);

// Generator anhalten: Ziel = Ist (kein weiterer Schritt)
void haltAtCurrent();

}  // namespace StepEngine
