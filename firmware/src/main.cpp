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

ThcSettings gSettings;

static void controlTask(void*) {
  if (esp_task_wdt_add(nullptr) != ESP_OK) Serial.println(F("FEHLER: Task-Watchdog nicht aktiv!"));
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

  Ui::begin();
  if (!ArcSensor::begin()) {
    Serial.println(F("FEHLER: ADS1115 nicht gefunden (I2C-Bus 1, 0x48)!"));
  }
  float v = gSettings.zRapid > gSettings.maxSpeed ? gSettings.zRapid : gSettings.maxSpeed;
  StepEngine::begin(gSettings.stepsPerMm, v, gSettings.accel);
  ThcController::begin();

  // Task watchdog: if the control loop hangs > 1 s -> restart.
  // On reset GPIO4 drops, the pulldown switches
  // the mux to FluidNC.
  if (esp_task_wdt_init(TASK_WDT_S, true) != ESP_OK) Serial.println(F("FEHLER: Task-Watchdog-Init"));

  // Control loop on core 1, together with the step timer (created in setup() on
  // core 1). Core 0 belongs to WiFi; that way its load does not disturb control.
  xTaskCreatePinnedToCore(controlTask, "thc_ctrl", 8192, nullptr,
                          configMAX_PRIORITIES - 2, nullptr, 1);

  Net::begin();
  Serial.println(F("ESP32-THC bereit."));
}

static void readSerial() {
  static char line[128];
  static size_t len = 0;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      line[len] = 0;
      if (len) Net::serialCommand(line);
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

  // Status every 500 ms on serial (for commissioning/logging)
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
