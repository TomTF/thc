// ============================================================
// ui_draw.h — OLED screen layout (128x64), without hardware access.
// The functions only draw into an Adafruit_GFX; that way they also run
// in the PC preview tool (test_host/ui_preview). Texts in the current
// device language (texts.h).
// ============================================================
#pragma once
#include <stdint.h>

class Adafruit_GFX;

namespace UiDraw {

struct MainView {
  const char* state;      // e.g. "AUS"/"OFF", "AKTIV"/"ACTIVE", "HOLD DIVE"
  bool  thcEngaged;       // THC not AUS (off) -> status field filled
  float soll;             // target voltage [V]
  float ist;              // filtered arc voltage [V]
  bool  adcOk;
  bool  editing;          // target value currently being changed with the knob
  bool  enOn;             // enable input
  bool  arcOn;            // Arc-OK input
  float deadband;         // deadband [V]
  float offsetMm;         // THC offset [mm]
  bool  showXY;
  float vxy;              // XY speed [mm/s]
  bool  muxFault;
  float lostMm;
  bool  savePending;
  bool  blink;            // clock for blinking hints
};

struct MenuView {
  const char* name;
  const char* unit;
  float val, lo, hi;
  int   decimals;
  int   idx, n;
  const char* valueText;  // nullptr = show val as a number; otherwise this word (language item)
};

void splash(Adafruit_GFX& g);
void mainScreen(Adafruit_GFX& g, const MainView& v);
void menuScreen(Adafruit_GFX& g, const MenuView& v);

}  // namespace UiDraw
