// ============================================================
// thc_settings.h — Laufzeit-Einstellungen, in NVS gespeichert
// ============================================================
#pragma once
#include <Arduino.h>
#include <Preferences.h>

struct ThcSettings {
  float targetVolts   = 128.0f;  // Sollspannung [V] (aus Hypertherm Cut-Chart)
  float deadbandVolts = 1.5f;    // Totband [V] — keine Korrektur innerhalb ±deadband
  float gain          = 0.35f;   // P-Verstärkung [mm/s pro Volt Fehler]
  float maxSpeed      = 12.0f;   // max. Z-Korrekturgeschwindigkeit [mm/s]
  float accel         = 400.0f;  // Z-Beschleunigung [mm/s^2] (>= FluidNC-Z-Beschleunigung)
  float stepsPerMm    = 400.0f;  // Z-Achse Schritte/mm (wie in FluidNC!)
  float maxOffsetMm   = 8.0f;    // max. THC-Auslenkung nach OBEN ab Schnittbeginn [mm]
  float maxDownMm     = 3.0f;    // max. THC-Auslenkung nach UNTEN ab Schnittbeginn [mm]
  float voltScale     = 100.0f;  // Arc-V pro ADC-Volt: Teilerverhältnis 50:1 x Vorteiler 2:1
  float voltOffset    = 0.0f;    // Kalibrier-Offset [V]
  uint32_t pierceDelayMs = 500;  // Wartezeit nach Arc-OK bis THC regelt [ms]
  float antiDiveDvDt  = 40.0f;   // Anti-Dive: Spannungsanstieg [V/s], ab dem eingefroren wird
  float filterAlpha   = 0.15f;   // EMA-Filterkoeffizient der Spannungsmessung
  float zRapid        = 40.0f;   // Durchreich-Geschwindigkeit für FluidNC-Z-Bewegungen bei Mux=THC [mm/s]
  float stepsPerMmXY  = 0.0f;    // X/Y Schritte/mm für Corner-Lock (0 = Corner-Lock aus)
  float cornerPct     = 80.0f;   // Corner-Lock: einfrieren unter x % der Schnittgeschwindigkeit

  // Werte aus dem Flash nie ungeprüft übernehmen (kaputte/alte Einträge)
  static float clampf(float v, float lo, float hi, float def) {
    if (v != v) return def;                        // NaN
    return v < lo ? lo : (v > hi ? hi : v);
  }
  void clampAll() {
    targetVolts   = clampf(targetVolts, 50, 220, 128);
    deadbandVolts = clampf(deadbandVolts, 0.2f, 10, 1.5f);
    gain          = clampf(gain, 0.05f, 2, 0.35f);
    maxSpeed      = clampf(maxSpeed, 1, 50, 12);
    accel         = clampf(accel, 50, 2000, 400);
    stepsPerMm    = clampf(stepsPerMm, 10, 6400, 400);
    maxOffsetMm   = clampf(maxOffsetMm, 1, 30, 8);
    maxDownMm     = clampf(maxDownMm, 0.5f, 10, 3);
    voltScale     = clampf(voltScale, 10, 300, 100);
    voltOffset    = clampf(voltOffset, -20, 20, 0);
    if (pierceDelayMs > 5000) pierceDelayMs = 5000;
    antiDiveDvDt  = clampf(antiDiveDvDt, 5, 500, 40);
    filterAlpha   = clampf(filterAlpha, 0.01f, 1, 0.15f);
    zRapid        = clampf(zRapid, 5, 100, 40);
    stepsPerMmXY  = clampf(stepsPerMmXY, 0, 6400, 0);
    cornerPct     = clampf(cornerPct, 0, 100, 80);
  }

  void load() {
    Preferences p;
    p.begin("thc", true);
    targetVolts   = p.getFloat("tgt",  targetVolts);
    deadbandVolts = p.getFloat("db",   deadbandVolts);
    gain          = p.getFloat("kp",   gain);
    maxSpeed      = p.getFloat("vmax", maxSpeed);
    accel         = p.getFloat("acc",  accel);
    stepsPerMm    = p.getFloat("spmm", stepsPerMm);
    maxOffsetMm   = p.getFloat("omax", maxOffsetMm);
    voltScale     = p.getFloat("vsc",  voltScale);
    voltOffset    = p.getFloat("voff", voltOffset);
    pierceDelayMs = p.getUInt ("pdly", pierceDelayMs);
    antiDiveDvDt  = p.getFloat("adv",  antiDiveDvDt);
    filterAlpha   = p.getFloat("fal",  filterAlpha);
    zRapid        = p.getFloat("zrap", zRapid);
    stepsPerMmXY  = p.getFloat("spxy", stepsPerMmXY);
    cornerPct     = p.getFloat("cpct", cornerPct);
    maxDownMm     = p.getFloat("mdn",  maxDownMm);
    p.end();
    clampAll();
  }

  void save() const {
    Preferences p;
    p.begin("thc", false);
    p.putFloat("tgt",  targetVolts);
    p.putFloat("db",   deadbandVolts);
    p.putFloat("kp",   gain);
    p.putFloat("vmax", maxSpeed);
    p.putFloat("acc",  accel);
    p.putFloat("spmm", stepsPerMm);
    p.putFloat("omax", maxOffsetMm);
    p.putFloat("vsc",  voltScale);
    p.putFloat("voff", voltOffset);
    p.putUInt ("pdly", pierceDelayMs);
    p.putFloat("adv",  antiDiveDvDt);
    p.putFloat("fal",  filterAlpha);
    p.putFloat("zrap", zRapid);
    p.putFloat("spxy", stepsPerMmXY);
    p.putFloat("cpct", cornerPct);
    p.putFloat("mdn",  maxDownMm);
    p.end();
  }
};

extern ThcSettings gSettings;
