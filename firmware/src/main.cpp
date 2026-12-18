// ============================================================
// main.cpp — ESP32 Torch Height Controller
// Hypertherm Powermax 45 SYNC  +  FluidNC (Corgi)
//
// Aufbau:
//  - Core 1 (Task, hohe Priorität): 200-Hz-Regelschleife (ADS1115 auf
//                   I2C-Bus 1, Zustandsmaschine), überwacht vom Task-Watchdog
//  - Core 1 (loop): UI (OLED auf I2C-Bus 0), Serial, Übernahme von
//                   Einstellungen aus dem WLAN
//  - Core 0: WLAN-Stack und Net-Task (WebSocket für Kerf, net.cpp)
//  - Timer-ISR 40 kHz: Schrittgenerator (step_engine.cpp)
//  - Bei Reset/Neustart fällt GPIO4 ab: der Pulldown auf der Platine
//    schaltet den Mux auf FluidNC zurück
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
    // Zyklus überzogen: einen Tick abgeben und den Takt neu aufsetzen, damit
    // loop() (UI, Serial, WLAN-Übernahme) auf Core 1 weiterlaufen kann.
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

  // Task-Watchdog: hängt die Regelschleife > 1 s -> Neustart.
  // Beim Reset fällt GPIO4 ab, der Pulldown schaltet
  // den Mux auf FluidNC.
  if (esp_task_wdt_init(TASK_WDT_S, true) != ESP_OK) Serial.println(F("FEHLER: Task-Watchdog-Init"));

  // Regelschleife auf Core 1, mit dem Schritt-Timer (in setup() auf Core 1
  // angelegt). Core 0 gehört dem WLAN; dessen Last stört die Regelung so nicht.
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

  // Status alle 500 ms auf Serial (für Inbetriebnahme/Logging)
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
