// ============================================================
// main.cpp — ESP32 Torch Height Controller
// Hypertherm Powermax 45 SYNC  +  FluidNC (Corgi)
//
// Structure:
//  - Core 1 (task, high priority): 200 Hz control loop (ADS1115 on
//                   I2C bus 1, state machine), supervised by the task watchdog
//  - Core 1 (loop): UI (OLED on I2C bus 0), serial, applying
//                   settings from WiFi
//  - Core 0: WiFi stack and net task (WebSocket for Kerf, net.cpp)
//  - Timer ISR 40 kHz: step generator (step_engine.cpp)
//  - On reset/restart GPIO4 drops: the pulldown on the board
//    switches the mux back to FluidNC
// ============================================================
#include <Arduino.h>
#include <esp_task_wdt.h>
#include "thc_config.h"
#include "thc_settings.h"
#include "step_engine.h"
#include "arc_sensor.h"
#include "thc_controller.h"
#include "ui.h"
#include "net.h"
#include "texts.h"
#include "console.h"

ThcSettings gSettings;

static void controlTask(void*) {
  if (esp_task_wdt_add(nullptr) != ESP_OK) Serial.println(tx(Txt::WDT_ADD));
  const TickType_t period = pdMS_TO_TICKS(1000 / CONTROL_LOOP_HZ);
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    ThcController::loop200Hz();
    esp_task_wdt_reset();
    // Cycle overran: yield one tick and restart the timing, so that
    // loop() (UI, serial, WiFi settings) on core 1 can keep running.
    if ((TickType_t)(xTaskGetTickCount() - last) >= period) {
      vTaskDelay(1);
      last = xTaskGetTickCount();
    } else {
      vTaskDelayUntil(&last, period);
    }
  }
}

void setup() {
  Serial.begin(115200);
  gSettings.load();
  Texts::setLang((Lang)gSettings.lang);

  Ui::begin();
  if (!ArcSensor::begin()) {
    Serial.println(tx(Txt::ADS_MISSING));
  }
  float v = gSettings.zRapid > gSettings.maxSpeed ? gSettings.zRapid : gSettings.maxSpeed;
  StepEngine::begin(gSettings.stepsPerMm, v, gSettings.accel);
  ThcController::begin();

  // Task watchdog: if the control loop hangs > 1 s -> restart.
  // On reset GPIO4 drops, the pulldown switches
  // the mux to FluidNC.
  if (esp_task_wdt_init(TASK_WDT_S, true) != ESP_OK) Serial.println(tx(Txt::WDT_INIT));

  // Control loop on core 1, together with the step timer (created in setup() on
  // core 1). Core 0 belongs to WiFi; that way its load does not disturb control.
  xTaskCreatePinnedToCore(controlTask, "thc_ctrl", 8192, nullptr,
                          configMAX_PRIORITIES - 2, nullptr, 1);

  Net::begin();
  Serial.println(tx(Txt::READY));
}

// Carries out one line of the serial console (commands: console.h).
static void runCommand(const char* line) {
  Console::Command c = Console::parse(line);
  switch (c.cmd) {
    case Console::Cmd::NONE:        break;
    case Console::Cmd::HELP:        Serial.print(tx(Txt::HELP)); break;
    case Console::Cmd::WIFI_STATUS: Net::printStatus(); break;
    case Console::Cmd::WIFI_CLEAR:  Net::storeCredentials("", ""); break;
    case Console::Cmd::WIFI_SET:    Net::storeCredentials(c.ssid, c.pass); break;
    case Console::Cmd::WIFI_USAGE:  Serial.println(tx(Txt::WIFI_USAGE)); break;
    case Console::Cmd::LANG_SHOW:   Serial.printf(tx(Txt::LANG_SHOW), Texts::name(Texts::lang())); break;
    case Console::Cmd::LANG_USAGE:  Serial.println(tx(Txt::LANG_USAGE)); break;
    case Console::Cmd::LANG_SET:
      // The menu edits a copy of the settings and would overwrite the change.
      if (Ui::menuOpen()) { Serial.println(tx(Txt::LANG_MENU_OPEN)); break; }
      gSettings.lang = (uint8_t)c.lang;
      Ui::settingsChanged();   // applies the language; saved once the THC is off
      Serial.printf(tx(Txt::LANG_SHOW), Texts::name(c.lang));
      break;
    case Console::Cmd::UNKNOWN:     Serial.println(tx(Txt::UNKNOWN_CMD)); break;
  }
}

static void readSerial() {
  static char line[128];
  static size_t len = 0;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      line[len] = 0;
      if (len) runCommand(line);
      len = 0;
    } else if (len < sizeof line - 1) {
      line[len++] = c;
    }
  }
}

void loop() {
  Ui::loop();
  Net::service();
  readSerial();

  // Status every 500 ms on serial (for commissioning/logging). The keys stay
  // the same in every language, so logs can be read by scripts.
  static uint32_t t = 0;
  if (millis() - t > 500) {
    t = millis();
    Serial.printf("state=%s V=%.1f soll=%.1f off=%.2fmm EN=%d ARC=%d dVdt=%.0f vXY=%.0f mux=%d/%d amb=%lu%s%s\n",
                  ThcController::stateName(), ArcSensor::volts(),
                  gSettings.targetVolts, ThcController::offsetMm(),
                  ThcController::enableInput(), ThcController::arcOkInput(),
                  ArcSensor::dvdt(), ThcController::xySpeed(),
                  StepEngine::muxIsThc(), StepEngine::muxReadback(),
                  (unsigned long)ThcController::ambiguousSwitches(),
                  ArcSensor::healthy() ? "" : " ADC!",
                  ThcController::muxFault() ? " MUX!" : "");
  }
  delay(5);
}
