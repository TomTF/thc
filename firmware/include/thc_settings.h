// ============================================================
// thc_settings.h — runtime settings, stored in NVS
// ============================================================
#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "texts.h"

struct ThcSettings {
  float targetVolts   = 128.0f;  // target voltage [V] (from Hypertherm cut chart)
  float deadbandVolts = 1.5f;    // deadband [V] — no correction within ±deadband
  float gain          = 0.35f;   // P gain [mm/s per volt of error]
  float maxSpeed      = 12.0f;   // max. Z correction speed [mm/s]
  float accel         = 400.0f;  // Z acceleration [mm/s^2] (>= FluidNC Z acceleration)
  float stepsPerMm    = 400.0f;  // Z axis steps/mm (same as in FluidNC!)
  float maxOffsetMm   = 8.0f;    // max. THC offset UPWARD from start of cut [mm]
  float maxDownMm     = 3.0f;    // max. THC offset DOWNWARD from start of cut [mm]
  float voltScale     = 100.0f;  // arc V per ADC volt: divider ratio 50:1 x prescaler 2:1
  float voltOffset    = 0.0f;    // calibration offset [V]
  uint32_t pierceDelayMs = 500;  // wait time after Arc-OK until the THC controls [ms]
  float antiDiveDvDt  = 40.0f;   // anti-dive: voltage rise [V/s] above which height is frozen
  float filterAlpha   = 0.15f;   // EMA filter coefficient of the voltage measurement
  float zRapid        = 40.0f;   // pass-through speed for FluidNC Z moves while mux=THC [mm/s]
  float stepsPerMmXY  = 0.0f;    // X/Y steps/mm for corner lock (0 = corner lock off)
  float cornerPct     = 80.0f;   // corner lock: freeze below x % of cut speed
  uint8_t lang        = DEFAULT_LANG;  // device language (Lang: 0 = de, 1 = en)

  // never take values from flash unchecked (broken/old entries)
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
    if (lang > 1) lang = DEFAULT_LANG;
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
    lang          = p.getUChar("lang", lang);   // missing key: build default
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
    p.putUChar("lang", lang);
    p.end();
  }
};

extern ThcSettings gSettings;
