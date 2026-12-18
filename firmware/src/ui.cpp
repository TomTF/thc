// ============================================================
// ui.cpp
// Hauptbildschirm: Soll-/Ist-Spannung, Zustand, Offset.
//   Drehen         -> Sollspannung in 0,5-V-Schritten
//   Kurzer Druck   -> Einstellmenü (Drehen = Wert, Druck = nächster Punkt)
//   Menüende       -> Einstellungen werden in NVS gespeichert
//
// NVS wird nur im Zustand AUS geschrieben: ein Flash-Write hält den
// Cache beider Kerne an und würde die Regelschleife im Schnitt stören.
//
// Der Drehencoder wird per GPIO-Interrupt dekodiert (nicht über PCNT):
// alle PCNT-Einheiten bleiben dem Schrittzähler vorbehalten.
// ============================================================
#include "ui.h"
#include "thc_config.h"
#include "thc_settings.h"
#include "thc_controller.h"
#include "arc_sensor.h"
#include "step_engine.h"
#include "ui_draw.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

namespace Ui {

static Adafruit_SSD1306 sOled(128, 64, &Wire, -1);
static bool sOledOk = false;

static uint32_t sLastDraw = 0;
static bool     sBtnPrev = false;
static uint32_t sBtnDownMs = 0;
static bool     sSavePending = false;
static uint32_t sDirtyMs = 0;

// ---- Encoder (Quadratur-Zustandstabelle, 4 Flanken je Rastung) ----
static volatile int32_t sEncCount = 0;
static volatile uint8_t sEncState = 0;
static int32_t sEncLast = 0;

static_assert(PIN_ENC_A >= 32 && PIN_ENC_B >= 32, "Encoder-Pins müssen >= 32 sein (GPIO.in1)");

static void IRAM_ATTR encIsr() {
  // Direkter Registerzugriff statt digitalRead() (schnell, kein Funktionsaufruf in der ISR)
  uint32_t in = GPIO.in1.val;
  uint8_t s = (uint8_t)((((in >> (PIN_ENC_A - 32)) & 1) << 1) | ((in >> (PIN_ENC_B - 32)) & 1));
  static const int8_t tbl[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
  sEncCount += tbl[(sEncState << 2) | s];
  sEncState = s;
}

static int encDelta() {
  int32_t now = sEncCount / 4;   // 1 Rastung = 4 Flanken
  int d = (int)(now - sEncLast);
  sEncLast = now;
  return d;
}

// ---- Menü ----
// Das Menü bearbeitet eine Kopie (sEdit); übernommen wird erst am Menüende.
// Geöffnet werden kann es nur, wenn der THC aus ist.
struct MenuItem { const char* name; const char* unit; float* val; float step; float lo; float hi; };
static ThcSettings sEdit;
static float sPierceF = 0;  // pierceDelayMs als float editierbar
static bool  sLongDone = false;
static MenuItem sMenu[] = {
  {"Totband",       "V",      &sEdit.deadbandVolts, 0.1f,  0.2f,  10.0f},
  {"Gain",          "mm/s/V", &sEdit.gain,          0.05f, 0.05f, 2.0f},
  {"Vmax",          "mm/s",   &sEdit.maxSpeed,      0.5f,  1.0f,  50.0f},
  {"Beschleunigung","mm/s2",  &sEdit.accel,         10.0f, 50.0f, 2000.0f},
  {"Z-Eilgang",     "mm/s",   &sEdit.zRapid,        1.0f,  5.0f,  100.0f},
  {"Steps/mm Z",    "",       &sEdit.stepsPerMm,    10.0f, 10.0f, 6400.0f},
  {"Max. hoch",     "mm",     &sEdit.maxOffsetMm,   0.5f,  1.0f,  30.0f},
  {"Max. runter",   "mm",     &sEdit.maxDownMm,     0.5f,  0.5f,  10.0f},
  {"Pierce-Zeit",   "ms",     &sPierceF,            50.0f, 0.0f,  5000.0f},
  {"V-Skalierung",  "V/V",    &sEdit.voltScale,     0.5f,  10.0f, 300.0f},
  {"V-Offset",      "V",      &sEdit.voltOffset,    0.5f, -20.0f, 20.0f},
  {"Anti-Dive",     "V/s",    &sEdit.antiDiveDvDt,  5.0f,  5.0f,  500.0f},
  {"Steps/mm XY",   "",       &sEdit.stepsPerMmXY,  10.0f, 0.0f,  6400.0f},
  {"Ecke",          "%",      &sEdit.cornerPct,     5.0f,  0.0f,  100.0f},
};
static constexpr int MENU_N = sizeof(sMenu) / sizeof(sMenu[0]);
static int  sMenuIdx = -1;   // -1 = Hauptbildschirm

bool begin() {
  // Diagnose: Ruhepegel der Leitungen (Pull-ups -> beide 1) und Teilnehmer am Bus
  pinMode(PIN_I2C_SDA, INPUT);
  pinMode(PIN_I2C_SCL, INPUT);
  delay(2);
  int sdaIdle = digitalRead(PIN_I2C_SDA), sclIdle = digitalRead(PIN_I2C_SCL);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);
  Wire.setTimeOut(20);
  uint8_t oledAddr = 0;
  Serial.printf("I2C-Bus 0 (Display): Ruhepegel SDA=%d SCL=%d, Teilnehmer:", sdaIdle, sclIdle);
  int found = 0;
  // Liegt eine Leitung auf LOW, ist der Bus unbrauchbar: nicht scannen und das
  // Display nicht ansprechen (die Bibliothek kann sonst hängen bleiben).
  for (uint8_t a = 0x08; a < 0x78 && sdaIdle && sclIdle; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.printf(" 0x%02X", a);
      found++;
      if (!oledAddr && (a == 0x3C || a == 0x3D)) oledAddr = a;
    }
  }
  Serial.println(found ? "" : " keine");
  if (!sdaIdle || !sclIdle) Serial.println(F("FEHLER: I2C-Leitung liegt auf LOW (Kurzschluss nach GND oder Display ohne Versorgung)"));

  sOledOk = oledAddr && sOled.begin(SSD1306_SWITCHCAPVCC, oledAddr);
  if (!sOledOk) Serial.println(F("FEHLER: OLED nicht gefunden (0x3C/0x3D)!"));
  if (sOledOk) {
    UiDraw::splash(sOled);
    sOled.display();
  }
  pinMode(PIN_ENC_A, INPUT_PULLUP);
  pinMode(PIN_ENC_B, INPUT_PULLUP);
  pinMode(PIN_ENC_SW, INPUT_PULLUP);
  uint32_t in = GPIO.in1.val;
  sEncState = (uint8_t)((((in >> (PIN_ENC_A - 32)) & 1) << 1) | ((in >> (PIN_ENC_B - 32)) & 1));
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_A), encIsr, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_B), encIsr, CHANGE);
  return sOledOk;
}

static void drawMain() {
  UiDraw::MainView v;
  v.state       = ThcController::stateName();
  v.thcEngaged  = ThcController::state() != ThcState::PASSTHROUGH;
  v.soll        = gSettings.targetVolts;
  v.ist         = ArcSensor::volts();
  v.adcOk       = ArcSensor::healthy();
  v.editing     = sDirtyMs != 0;
  v.enOn        = ThcController::enableInput();
  v.arcOn       = ThcController::arcOkInput();
  v.deadband    = gSettings.deadbandVolts;
  v.offsetMm    = ThcController::offsetMm();
  v.showXY      = gSettings.stepsPerMmXY > 0;
  v.vxy         = ThcController::xySpeed();
  v.muxFault    = ThcController::muxFault();
  v.lostMm      = ThcController::lostMm();
  v.savePending = sSavePending || sDirtyMs != 0;
  v.blink       = (millis() / 500) & 1;
  UiDraw::mainScreen(sOled, v);
  sOled.display();
}

static void drawMenu() {
  const MenuItem& m = sMenu[sMenuIdx];
  UiDraw::MenuView v;
  v.name = m.name;
  v.unit = m.unit;
  v.val  = *m.val;
  v.lo   = m.lo;
  v.hi   = m.hi;
  v.decimals = m.step >= 1.0f ? 0 : (m.step >= 0.1f ? 1 : 2);
  v.idx  = sMenuIdx;
  v.n    = MENU_N;
  UiDraw::menuScreen(sOled, v);
  sOled.display();
}

static void applyKinematics() {
  // Generator fährt mit Z-Eilgang (Durchreichen von FluidNC-Bewegungen);
  // die THC-Korrekturen selbst sind durch "Vmax" im Regler begrenzt.
  float v = gSettings.zRapid > gSettings.maxSpeed ? gSettings.zRapid : gSettings.maxSpeed;
  StepEngine::setKinematics(gSettings.stepsPerMm, v, gSettings.accel);
}

bool menuOpen() { return sMenuIdx >= 0; }

void settingsChanged() {
  applyKinematics();
  sSavePending = true;  // gespeichert wird wie beim Menü erst bei THC aus
}

void loop() {
  // ---- Encoder ----
  int d = encDelta();
  if (d != 0) {
    if (sMenuIdx < 0) {
      gSettings.targetVolts += 0.5f * d;
      gSettings.targetVolts = constrain(gSettings.targetVolts, 50.0f, 220.0f);
      sDirtyMs = millis();
    } else {
      MenuItem& m = sMenu[sMenuIdx];
      *m.val = constrain(*m.val + m.step * d, m.lo, m.hi);
    }
  }

  // ---- Taster: kurz = Menü (nur bei THC aus), lang (2 s) = Fehler quittieren ----
  bool btn = !digitalRead(PIN_ENC_SW);
  bool thcOff = ThcController::state() == ThcState::PASSTHROUGH;
  if (btn && !sBtnPrev) { sBtnDownMs = millis(); sLongDone = false; }
  if (btn && !sLongDone && millis() - sBtnDownMs >= 2000) {
    sLongDone = true;
    if (ThcController::muxFault()) ThcController::ackFault();
  }
  if (!btn && sBtnPrev && millis() - sBtnDownMs > 20 && millis() - sBtnDownMs < 600) {
    if (sMenuIdx < 0) {
      if (thcOff) {
        sEdit = gSettings;
        sPierceF = (float)sEdit.pierceDelayMs;
        sMenuIdx = 0;
      }
    } else {
      sMenuIdx++;
      if (sMenuIdx >= MENU_N) {
        sMenuIdx = -1;
        sEdit.pierceDelayMs = (uint32_t)sPierceF;
        sEdit.targetVolts = gSettings.targetVolts;   // Sollwert wird separat am Hauptbildschirm gestellt
        sEdit.clampAll();
        gSettings = sEdit;
        applyKinematics();
        sSavePending = true;
      }
    }
  }
  // THC wird während des Menüs aktiv: Menü verwerfen (nichts übernehmen)
  if (sMenuIdx >= 0 && !thcOff) sMenuIdx = -1;
  sBtnPrev = btn;

  // Sollspannung 3 s nach letzter Änderung zum Speichern vormerken
  if (sDirtyMs && millis() - sDirtyMs > 3000) {
    sDirtyMs = 0;
    sSavePending = true;
  }
  // Speichern nur, wenn der THC aus ist (kein Flash-Write im Schnitt)
  if (sSavePending && ThcController::state() == ThcState::PASSTHROUGH) {
    gSettings.save();
    sSavePending = false;
  }

  // ---- Zeichnen ----
  if (sOledOk && millis() - sLastDraw >= UI_REFRESH_MS) {
    sLastDraw = millis();
    if (sMenuIdx < 0) drawMain();
    else              drawMenu();
  }
}

}  // namespace Ui
