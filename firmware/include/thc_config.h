// ============================================================
// thc_config.h — Pinbelegung und Kompilierzeit-Konstanten
// ESP32 DevKit (30-Pin NodeMCU / 38-Pin DevKitC) auf THC-Platine Rev A
// ============================================================
#pragma once
#include <Arduino.h>

// ---------- Pinbelegung (THC-Platine Rev A) ----------
// I2C-Bus 0: nur OLED (abgesetzt über Bedien-Stecker J_UI)
constexpr int PIN_I2C_SDA = 21;
constexpr int PIN_I2C_SCL = 22;

// I2C-Bus 1: nur ADS1115 hinter dem I2C-Isolator (eigener Bus, damit
// OLED-Zugriffe die Regelschleife nicht blockieren und ein gestörter
// Messbus die Anzeige nicht lahmlegt)
constexpr int PIN_ADC_SDA = 18;
constexpr int PIN_ADC_SCL = 19;

// Drehencoder (EC11 mit Taster, über J_UI)
constexpr int PIN_ENC_A  = 32;
constexpr int PIN_ENC_B  = 33;
constexpr int PIN_ENC_SW = 25;   // aktiv LOW

// Steuereingänge (über Optokoppler, aktiv LOW am GPIO)
constexpr int PIN_THC_ENABLE = 26;  // von Corgi User-Output (M62/M63 P0)
constexpr int PIN_ARC_OK     = 27;  // von CPC Pin 12/14 (Transfer-Relais)

// Z-Achse: Signale von FluidNC (über 10k/20k-Teiler)
constexpr int PIN_ZSTEP_IN = 36;    // nur Eingang (SVP)
constexpr int PIN_ZDIR_IN  = 39;    // nur Eingang (SVN)

// X-/Y-STEP-Abgriff (über 10k/20k-Teiler) für Corner-Lock
constexpr int PIN_XSTEP_IN = 34;    // nur Eingang
constexpr int PIN_YSTEP_IN = 35;    // nur Eingang

// Z-Achse: vom ESP32 erzeugte Signale (zum 74ACT157 Eingang B)
constexpr int PIN_ZSTEP_OUT = 16;
constexpr int PIN_ZDIR_OUT  = 17;

// Multiplexer: LOW = FluidNC (Durchleitung), HIGH = THC.
// 10k-Pulldown auf der Platine: bei Boot, Reset oder Absturz-Neustart
// (Task-Watchdog) steht der Mux automatisch auf FluidNC.
constexpr int PIN_MUX_SELECT   = 4;
constexpr int PIN_MUX_READBACK = 13;  // tatsächlicher SELECT-Pegel am Mux

// Status-LED (DevKit onboard)
constexpr int PIN_LED = 2;

// ---------- Signalpolarität ----------
constexpr bool ENABLE_ACTIVE_LOW = true;   // Optokoppler zieht auf GND
constexpr bool ARC_OK_ACTIVE_LOW = true;   // Optokoppler zieht auf GND
constexpr bool DIR_UP_LEVEL      = true;   // Pegel von Z-DIR bei Fahrt nach OBEN
                                           // (an Maschine prüfen und ggf. invertieren)

// ---------- Regelungs-/Timing-Konstanten ----------
constexpr uint32_t CONTROL_LOOP_HZ   = 200;    // Regelschleife
constexpr uint32_t STEPGEN_TICK_HZ   = 40000;  // Schrittgenerator-ISR
constexpr uint32_t UI_REFRESH_MS     = 100;    // OLED-Update
constexpr uint32_t ADC_SPS           = 860;    // ADS1115 Datenrate
constexpr uint32_t MUX_QUIET_MS      = 20;     // Z muss so lange ruhig sein, bevor umgeschaltet wird
constexpr uint32_t TASK_WDT_S        = 1;      // Task-Watchdog der Regelschleife

// ---------- Grenzwerte für Plausibilität ----------
constexpr float ARC_V_MIN_VALID = 50.0f;   // darunter: kein gültiger Bogen
constexpr float ARC_V_MAX_VALID = 250.0f;  // darüber: Messfehler/offener Kreis
constexpr int32_t FN_DELTA_MAX  = 4000;    // mehr FluidNC-Z-Schritte pro 5 ms = Zählerfehler
