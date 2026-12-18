// PC preview of the OLED screens: renders ui_draw.cpp with the real
// Adafruit_GFX library into a 128x64 buffer and writes PGM images.
// Usage: see run_ui_preview.sh
#include <Adafruit_GFX.h>
#include <cstdio>
#include "ui_draw.h"

static void save(GFXcanvas1& c, const char* name) {
  char path[128];
  snprintf(path, sizeof path, "out/%s.pgm", name);
  FILE* f = fopen(path, "wb");
  if (!f) { perror(path); return; }
  fprintf(f, "P5\n128 64\n255\n");
  for (int y = 0; y < 64; y++)
    for (int x = 0; x < 128; x++) fputc(c.getPixel(x, y) ? 255 : 0, f);
  fclose(f);
  printf("%s\n", path);
}

int main() {
  GFXcanvas1 c(128, 64);
  UiDraw::splash(c); save(c, "1_start");

  UiDraw::MainView v{};
  v.state = "AUS"; v.soll = 128.0f; v.ist = 0.0f; v.adcOk = false; v.blink = true;
  v.deadband = 1.0f; v.showXY = true;
  UiDraw::mainScreen(c, v); save(c, "2_off_no_adc");

  v.adcOk = true; v.editing = true; v.soll = 126.5f; v.savePending = true;
  UiDraw::mainScreen(c, v); save(c, "3_target_turning");

  v = {}; v.state = "AKTIV"; v.thcEngaged = true; v.soll = 128.0f; v.ist = 130.4f; v.adcOk = true;
  v.enOn = true; v.arcOn = true; v.deadband = 1.0f; v.offsetMm = -0.85f; v.showXY = true; v.vxy = 1850;
  UiDraw::mainScreen(c, v); save(c, "4_active");

  v.state = "HOLD DIVE"; v.ist = 121.7f; v.offsetMm = 1.25f;
  UiDraw::mainScreen(c, v); save(c, "5_hold");

  v.state = "AUS"; v.thcEngaged = false; v.enOn = false; v.arcOn = false; v.muxFault = true; v.lostMm = 0.4f;
  UiDraw::mainScreen(c, v); save(c, "6_mux_fault");

  UiDraw::MenuView m{"Totband", "V", 1.0f, 0.2f, 10.0f, 1, 0, 14};
  UiDraw::menuScreen(c, m); save(c, "7_menu_deadband");
  m = {"Gain", "mm/s/V", 0.35f, 0.05f, 2.0f, 2, 1, 14};
  UiDraw::menuScreen(c, m); save(c, "8_menu_gain");
  m = {"Ecke", "%", 60.0f, 0.0f, 100.0f, 0, 13, 14};
  UiDraw::menuScreen(c, m); save(c, "9_menu_end");
  return 0;
}
