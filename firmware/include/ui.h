// ============================================================
// ui.h — OLED display (SSD1306 128x64) and rotary encoder control
// ============================================================
#pragma once
#include <Arduino.h>

namespace Ui {

bool begin();
void loop();   // call cyclically from the main loop
bool menuOpen();         // settings menu open (then no remote changes)
void settingsChanged();  // gSettings was changed (WiFi): apply and save

}  // namespace Ui
