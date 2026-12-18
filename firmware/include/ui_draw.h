// ============================================================
// ui_draw.h — Bildschirmaufbau des OLED (128x64), ohne Hardwarezugriff.
// Die Funktionen zeichnen nur in ein Adafruit_GFX; dadurch laufen sie
// auch im PC-Vorschautool (test_host/ui_preview).
// ============================================================
#pragma once
#include <stdint.h>

class Adafruit_GFX;

namespace UiDraw {

struct MainView {
  const char* state;      // z. B. "AUS", "AKTIV", "HOLD DIVE"
  bool  thcEngaged;       // THC nicht AUS -> Statusfeld gefüllt
  float soll;             // Sollspannung [V]
  float ist;              // gefilterte Bogenspannung [V]
  bool  adcOk;
  bool  editing;          // Sollwert gerade am Drehknopf verstellt
  bool  enOn;             // Enable-Eingang
  bool  arcOn;            // Arc-OK-Eingang
  float deadband;         // Totband [V]
  float offsetMm;         // THC-Auslenkung [mm]
  bool  showXY;
  float vxy;              // XY-Geschwindigkeit [mm/s]
  bool  muxFault;
  float lostMm;
  bool  savePending;
  bool  blink;            // Takt für blinkende Hinweise
};

struct MenuView {
  const char* name;
  const char* unit;
  float val, lo, hi;
  int   decimals;
  int   idx, n;
};

void splash(Adafruit_GFX& g);
void mainScreen(Adafruit_GFX& g, const MainView& v);
void menuScreen(Adafruit_GFX& g, const MenuView& v);

}  // namespace UiDraw
