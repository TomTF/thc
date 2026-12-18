// ============================================================
// ui.h — OLED-Anzeige (SSD1306 128x64) und Drehencoder-Bedienung
// ============================================================
#pragma once
#include <Arduino.h>

namespace Ui {

bool begin();
void loop();   // zyklisch aus der Hauptschleife aufrufen
bool menuOpen();         // Einstellmenü offen (dann keine Fernänderung)
void settingsChanged();  // gSettings wurde geändert (WLAN): übernehmen und speichern

}  // namespace Ui
