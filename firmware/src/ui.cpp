// ============================================================
// ui.cpp
// Main screen: target/actual voltage, state, offset.
//   Turn           -> target voltage in 0.5 V steps
//   Short press    -> settings menu (turn = value, press = next item)
//   End of menu    -> settings are saved to NVS
//   Last menu item -> language (Sprache/Language), applied at the end of the menu
//
// NVS is only written in state AUS (off): a flash write stalls the
// cache of both cores and would disturb the control loop during a cut.
//
// The rotary encoder is decoded via GPIO interrupt (not via PCNT):
// all PCNT units stay reserved for the step counter.
// ============================================================
#include "ui.h"
#include "thc_config.h"
#include "thc_settings.h"
#include "thc_controller.h"
#include "arc_sensor.h"
#include "step_engine.h"
#include "ui_draw.h"
#include "texts.h"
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

// ---- Encoder (quadrature state table, 4 edges per detent) ----
static volatile int32_t sEncCount = 0;
static volatile uint8_t sEncState = 0;
static int32_t sEncLast = 0;

static_assert(PIN_ENC_A >= 32 && PIN_ENC_B >= 32, "Encoder pins must be >= 32 (GPIO.in1)");

static void IRAM_ATTR encIsr() {
  // Direct register access instead of digitalRead() (fast, no function call in the ISR)
  uint32_t in = GPIO.in1.val;
  uint8_t s = (uint8_t)((((in >> (PIN_ENC_A - 32)) & 1) << 1) | ((in >> (PIN_ENC_B - 32)) & 1));
  static const int8_t tbl[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
  sEncCount += tbl[(sEncState << 2) | s];
  sEncState = s;
}

static int encDelta() {
  int32_t now = sEncCount / 4;   // 1 detent = 4 edges
  int d = (int)(now - sEncLast);
  sEncLast = now;
  return d;
}

// ---- Menu ----
// The menu edits a copy (sEdit); it is only applied at the end of the menu.
// It can only be opened while the THC is off.
struct MenuItem { Txt::Id name; const char* unit; float* val; float step; float lo; float hi; };
static ThcSettings sEdit;
static float sPierceF = 0;  // pierceDelayMs, editable as float
static float sLangF = 0;    // lang, editable as float (0 = de, 1 = en)
static bool  sLongDone = false;
static MenuItem sMenu[] = {
  {Txt::M_DEADBAND, "V",      &sEdit.deadbandVolts, 0.1f,  0.2f,  10.0f},
  {Txt::M_GAIN,     "mm/s/V", &sEdit.gain,          0.05f, 0.05f, 2.0f},
  {Txt::M_VMAX,     "mm/s",   &sEdit.maxSpeed,      0.5f,  1.0f,  50.0f},
  {Txt::M_ACCEL,    "mm/s2",  &sEdit.accel,         10.0f, 50.0f, 2000.0f},
  {Txt::M_ZRAPID,   "mm/s",   &sEdit.zRapid,        1.0f,  5.0f,  100.0f},
  {Txt::M_SPMM_Z,   "",       &sEdit.stepsPerMm,    10.0f, 10.0f, 6400.0f},
  {Txt::M_MAX_UP,   "mm",     &sEdit.maxOffsetMm,   0.5f,  1.0f,  30.0f},
  {Txt::M_MAX_DOWN, "mm",     &sEdit.maxDownMm,     0.5f,  0.5f,  10.0f},
  {Txt::M_PIERCE,   "ms",     &sPierceF,            50.0f, 0.0f,  5000.0f},
  {Txt::M_VSCALE,   "V/V",    &sEdit.voltScale,     0.5f,  10.0f, 300.0f},
  {Txt::M_VOFFSET,  "V",      &sEdit.voltOffset,    0.5f, -20.0f, 20.0f},
  {Txt::M_ANTIDIVE, "V/s",    &sEdit.antiDiveDvDt,  5.0f,  5.0f,  500.0f},
  {Txt::M_SPMM_XY,  "",       &sEdit.stepsPerMmXY,  10.0f, 0.0f,  6400.0f},
  {Txt::M_CORNER,   "%",      &sEdit.cornerPct,     5.0f,  0.0f,  100.0f},
  {Txt::M_LANG,     "",       &sLangF,              1.0f,  0.0f,  1.0f},
};
static constexpr int MENU_N = sizeof(sMenu) / sizeof(sMenu[0]);
static int  sMenuIdx = -1;   // -1 = main screen

bool begin() {
  // Diagnostics: idle level of the lines (pull-ups -> both 1) and devices on the bus
  pinMode(PIN_I2C_SDA, INPUT);
  pinMode(PIN_I2C_SCL, INPUT);
  delay(2);
  int sdaIdle = digitalRead(PIN_I2C_SDA), sclIdle = digitalRead(PIN_I2C_SCL);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);
  Wire.setTimeOut(20);
  uint8_t oledAddr = 0;
  Serial.printf(tx(Txt::I2C_SCAN), sdaIdle, sclIdle);
  int found = 0;
  // If a line is stuck LOW, the bus is unusable: do not scan and do not
  // talk to the display (otherwise the library can hang).
  for (uint8_t a = 0x08; a < 0x78 && sdaIdle && sclIdle; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.printf(" 0x%02X", a);
      found++;
      if (!oledAddr && (a == 0x3C || a == 0x3D)) oledAddr = a;
    }
  }
  Serial.println(found ? "" : tx(Txt::I2C_NONE));
  if (!sdaIdle || !sclIdle) Serial.println(tx(Txt::I2C_STUCK));

  sOledOk = oledAddr && sOled.begin(SSD1306_SWITCHCAPVCC, oledAddr);
  if (!sOledOk) Serial.println(tx(Txt::OLED_MISSING));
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
  v.name = tx(m.name);
  v.unit = m.unit;
  v.val  = *m.val;
  v.lo   = m.lo;
  v.hi   = m.hi;
  v.decimals = m.step >= 1.0f ? 0 : (m.step >= 0.1f ? 1 : 2);
  v.idx  = sMenuIdx;
  v.n    = MENU_N;
  v.valueText = m.val == &sLangF ? Texts::name(sLangF >= 0.5f ? Lang::EN : Lang::DE) : nullptr;
  UiDraw::menuScreen(sOled, v);
  sOled.display();
}

static void applySettings() {
  // The generator runs at Z rapid speed (passing through FluidNC moves);
  // the THC corrections themselves are limited by "Vmax" in the controller.
  float v = gSettings.zRapid > gSettings.maxSpeed ? gSettings.zRapid : gSettings.maxSpeed;
  StepEngine::setKinematics(gSettings.stepsPerMm, v, gSettings.accel);
  Texts::setLang((Lang)gSettings.lang);
}

bool menuOpen() { return sMenuIdx >= 0; }

void settingsChanged() {
  applySettings();
  sSavePending = true;  // as with the menu, saving happens only once the THC is off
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

  // ---- Button: short = menu (only with THC off), long (2 s) = acknowledge fault ----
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
        sLangF = (float)sEdit.lang;
        sMenuIdx = 0;
      }
    } else {
      sMenuIdx++;
      if (sMenuIdx >= MENU_N) {
        sMenuIdx = -1;
        sEdit.pierceDelayMs = (uint32_t)sPierceF;
        sEdit.lang = sLangF >= 0.5f ? (uint8_t)Lang::EN : (uint8_t)Lang::DE;
        sEdit.targetVolts = gSettings.targetVolts;   // target value is set separately on the main screen
        sEdit.clampAll();
        gSettings = sEdit;
        applySettings();
        sSavePending = true;
      }
    }
  }
  // THC becomes active while the menu is open: discard the menu (apply nothing)
  if (sMenuIdx >= 0 && !thcOff) sMenuIdx = -1;
  sBtnPrev = btn;

  // Mark the target voltage for saving 3 s after the last change
  if (sDirtyMs && millis() - sDirtyMs > 3000) {
    sDirtyMs = 0;
    sSavePending = true;
  }
  // Save only when the THC is off (no flash write during a cut)
  if (sSavePending && ThcController::state() == ThcState::PASSTHROUGH) {
    gSettings.save();
    sSavePending = false;
  }

  // ---- Drawing ----
  if (sOledOk && millis() - sLastDraw >= UI_REFRESH_MS) {
    sLastDraw = millis();
    if (sMenuIdx < 0) drawMain();
    else              drawMenu();
  }
}

}  // namespace Ui
