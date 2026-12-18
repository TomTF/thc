// PC preview of the OLED screens: renders ui_draw.cpp with the real
// Adafruit_GFX library into a 128x64 buffer and writes PGM images.
// Usage: see run_ui_preview.sh. Argument: de or en (default en),
// images go to out/<lang>/.
#include <Adafruit_GFX.h>
#include <cstdio>
#include "texts.h"
#include "ui_draw.h"

static const char* gDir = "out/en";

static void save(GFXcanvas1& c, const char* name) {
  char path[128];
  snprintf(path, sizeof path, "%s/%s.pgm", gDir, name);
  FILE* f = fopen(path, "wb");
  if (!f) { perror(path); return; }
  fprintf(f, "P5\n128 64\n255\n");
  for (int y = 0; y < 64; y++)
    for (int x = 0; x < 128; x++) fputc(c.getPixel(x, y) ? 255 : 0, f);
  fclose(f);
  printf("%s\n", path);
}

int main(int argc, char** argv) {
  Lang lang = Lang::EN;
  if (argc > 1 && !Texts::parseLang(argv[1], lang)) { fprintf(stderr, "language: de or en\n"); return 1; }
  Texts::setLang(lang);
  gDir = lang == Lang::DE ? "out/de" : "out/en";

  GFXcanvas1 c(128, 64);
  UiDraw::splash(c); save(c, "1_start");

  UiDraw::MainView v{};
  v.state = tx(Txt::ST_OFF); v.soll = 128.0f; v.ist = 0.0f; v.adcOk = false; v.blink = true;
  v.deadband = 1.0f; v.showXY = true;
  UiDraw::mainScreen(c, v); save(c, "2_off_no_adc");

  v.adcOk = true; v.editing = true; v.soll = 126.5f; v.savePending = true;
  UiDraw::mainScreen(c, v); save(c, "3_target_turning");

  v = {}; v.state = tx(Txt::ST_ACTIVE); v.thcEngaged = true; v.soll = 128.0f; v.ist = 130.4f; v.adcOk = true;
  v.enOn = true; v.arcOn = true; v.deadband = 1.0f; v.offsetMm = -0.85f; v.showXY = true; v.vxy = 1850;
  UiDraw::mainScreen(c, v); save(c, "4_active");

  // The longest state name, with the save dot next to it
  v.state = tx(Txt::ST_HOLD_CORNER); v.ist = 121.7f; v.offsetMm = 1.25f; v.vxy = 420; v.savePending = true;
  UiDraw::mainScreen(c, v); save(c, "5_hold");

  v.state = tx(Txt::ST_OFF); v.thcEngaged = false; v.enOn = false; v.arcOn = false; v.muxFault = true; v.lostMm = 0.4f;
  v.savePending = false;
  UiDraw::mainScreen(c, v); save(c, "6_mux_fault");

  UiDraw::MenuView m{tx(Txt::M_DEADBAND), "V", 1.0f, 0.2f, 10.0f, 1, 0, 15, nullptr};
  UiDraw::menuScreen(c, m); save(c, "7_menu_deadband");
  m = {tx(Txt::M_ACCEL), "mm/s2", 400.0f, 50.0f, 2000.0f, 0, 3, 15, nullptr};
  UiDraw::menuScreen(c, m); save(c, "8_menu_accel");
  m = {tx(Txt::M_LANG), "", 1.0f, 0.0f, 1.0f, 0, 14, 15, Texts::name(lang)};
  UiDraw::menuScreen(c, m); save(c, "9_menu_language");
  return 0;
}
