// ============================================================
// ui_draw.cpp — screen layout (128x64, monochrome)
//
//  Main screen
//   ┌──────────────────────────────┐
//   │(AKTIV)            • [EN][ARC]│  status field; filled when the THC is engaged
//   │SOLL           ┊ IST          │
//   │       128.0   ┊       129.4  │  large digits; SOLL (target) inverted while turning
//   │(─────────┃▬▬▬▬──────────────)│  deviation IST−SOLL (actual−target, ±10 V), deadband marks
//   │▲ +1.25 mm           1850 mm/s│  Z offset, XY speed
//   └──────────────────────────────┘
//  Drawn here in German; in English SOLL/IST read "SET V"/"ARC V".
//  All texts come from texts.h; their width limits are noted there.
// ============================================================
#include "ui_draw.h"
#include "texts.h"
#include <Adafruit_GFX.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

namespace UiDraw {

static constexpr uint16_t ON = 1, OFF = 0;
static constexpr int16_t W = 128;

// ---- Text helpers -----------------------------------------------------
static int16_t smallW(const char* s) { size_t n = strlen(s); return n ? (int16_t)(6 * n - 1) : 0; }

static void small(Adafruit_GFX& g, int16_t x, int16_t y, const char* s, uint16_t c = ON) {
  g.setFont(nullptr);
  g.setTextSize(1);
  g.setTextColor(c);            // transparent: also works on filled areas
  g.setCursor(x, y);
  g.print(s);
}

static void smallCenter(Adafruit_GFX& g, int16_t y, const char* s, uint16_t c = ON) {
  small(g, (W - smallW(s)) / 2, y, s, c);
}

static int16_t bigW(Adafruit_GFX& g, const char* s) {
  g.setFont(&FreeSansBold12pt7b);
  int16_t x1, y1; uint16_t w, h;
  g.getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  g.setFont(nullptr);
  return (int16_t)(x1 + w);
}

static void big(Adafruit_GFX& g, int16_t x, int16_t baseline, const char* s, uint16_t c = ON) {
  g.setFont(&FreeSansBold12pt7b);
  g.setTextSize(1);
  g.setTextColor(c);
  g.setCursor(x, baseline);
  g.print(s);
  g.setFont(nullptr);
}

// Rounded field with small text, filled or as an outline. Returns the width.
static int16_t pill(Adafruit_GFX& g, int16_t x, int16_t y, const char* s, bool filled) {
  int16_t w = smallW(s) + 7;
  if (filled) { g.fillRoundRect(x, y, w, 11, 3, ON); small(g, x + 4, y + 2, s, OFF); }
  else        { g.drawRoundRect(x, y, w, 11, 3, ON); small(g, x + 4, y + 2, s, ON); }
  return w;
}

static void dottedV(Adafruit_GFX& g, int16_t x, int16_t y0, int16_t y1) {
  for (int16_t y = y0; y <= y1; y += 2) g.drawPixel(x, y, ON);
}

// ---- Splash screen ----------------------------------------------------
void splash(Adafruit_GFX& g) {
  g.setTextWrap(false);
  g.fillScreen(OFF);
  g.setFont(&FreeSansBold18pt7b);
  int16_t x1, y1; uint16_t w, h;
  g.getTextBounds("THC", 0, 0, &x1, &y1, &w, &h);
  g.setTextColor(ON);
  g.setCursor((W - (int16_t)w) / 2 - x1, 29);
  g.print("THC");
  g.setFont(nullptr);
  g.drawFastHLine(14, 35, 100, ON);
  smallCenter(g, 41, tx(Txt::SPLASH_LINE));
  smallCenter(g, 53, "ESP32 / Powermax 45");
}

// ---- Main screen ------------------------------------------------------
void mainScreen(Adafruit_GFX& g, const MainView& v) {
  char buf[24];
  g.setTextWrap(false);
  g.fillScreen(OFF);

  // Header: state on the left, inputs on the right
  pill(g, 0, 0, v.state, v.thcEngaged);
  int16_t xArc = W - (smallW("ARC") + 7);
  int16_t xEn  = xArc - 3 - (smallW("EN") + 7);
  pill(g, xArc, 0, "ARC", v.arcOn);
  pill(g, xEn,  0, "EN",  v.enOn);
  if (v.savePending) g.fillCircle(xEn - 6, 5, 2, ON);     // dot: will be saved

  // Labels
  small(g, 0, 15, tx(Txt::LBL_TARGET));
  small(g, 67, 15, tx(Txt::LBL_ACTUAL));
  if (!v.adcOk && v.blink) small(g, 67 + smallW(tx(Txt::LBL_ACTUAL)) + 6, 15, "ADC!");
  dottedV(g, 63, 15, 41);

  // Target value (inverted while the knob is being turned)
  snprintf(buf, sizeof buf, "%.1f", v.soll);
  if (v.editing) {
    g.fillRoundRect(0, 22, 61, 21, 3, ON);
    big(g, 58 - bigW(g, buf), 40, buf, OFF);
  } else {
    big(g, 58 - bigW(g, buf), 40, buf);
  }

  // Actual value
  if (v.adcOk) snprintf(buf, sizeof buf, "%.1f", v.ist);
  else         snprintf(buf, sizeof buf, "--.-");
  big(g, 126 - bigW(g, buf), 40, buf);

  if (v.muxFault) {
    // Latched fault: replaces bar and footer
    g.fillRoundRect(0, 44, W, 20, 3, ON);
    smallCenter(g, 46, tx(v.lostMm != 0.0f ? Txt::MUX_FAULT_REREF : Txt::MUX_FAULT), OFF);
    smallCenter(g, 55, tx(Txt::HOLD_BUTTON), OFF);
    return;
  }

  // Deviation bar actual - target, ±10 V over half the width
  const int16_t cx = 64, by = 46, bh = 7;
  const float pxPerV = 60.0f / 10.0f;
  g.drawRoundRect(0, by, W, bh, 3, ON);
  g.drawFastVLine(cx, by - 2, bh + 4, ON);
  int16_t db = (int16_t)lroundf(v.deadband * pxPerV);
  if (db > 1 && db < 60) {
    g.drawFastVLine(cx - db, by - 2, 2, ON);
    g.drawFastVLine(cx + db, by - 2, 2, ON);
  }
  if (v.arcOn && v.adcOk) {
    float d = (v.ist - v.soll) * pxPerV;
    if (d > 61) d = 61;
    if (d < -61) d = -61;
    int16_t len = (int16_t)lroundf(d);
    if (len > 0) g.fillRect(cx + 1, by + 2, len, bh - 4, ON);
    if (len < 0) g.fillRect(cx + len, by + 2, -len, bh - 4, ON);
  }

  // Footer: Z offset with direction arrow, XY speed
  const int16_t fy = 56;
  if (v.offsetMm > 0.005f)       g.fillTriangle(0, fy + 6, 6, fy + 6, 3, fy, ON);
  else if (v.offsetMm < -0.005f) g.fillTriangle(0, fy, 6, fy, 3, fy + 6, ON);
  else                           g.drawFastHLine(0, fy + 3, 7, ON);
  snprintf(buf, sizeof buf, "%+.2f mm", v.offsetMm);
  small(g, 11, fy, buf);
  if (v.showXY) {
    snprintf(buf, sizeof buf, "%.0f mm/s", v.vxy);
    small(g, W - smallW(buf), fy, buf);
  }
}

// ---- Settings menu ----------------------------------------------------
void menuScreen(Adafruit_GFX& g, const MenuView& v) {
  char buf[24];
  g.setTextWrap(false);
  g.fillScreen(OFF);

  // Header
  g.fillRoundRect(0, 0, W, 11, 3, ON);
  small(g, 4, 2, tx(Txt::MENU_TITLE), OFF);
  snprintf(buf, sizeof buf, "%d/%d", v.idx + 1, v.n);
  small(g, W - 4 - smallW(buf), 2, buf, OFF);

  // Name, value with unit
  smallCenter(g, 16, v.name);
  if (v.valueText) {
    // Choice shown as a word (language): no unit, no range bar
    big(g, (W - bigW(g, v.valueText)) / 2, 45, v.valueText);
    smallCenter(g, 56, tx(v.idx >= v.n - 1 ? Txt::MENU_SAVE : Txt::MENU_NEXT));
    return;
  }
  snprintf(buf, sizeof buf, "%.*f", v.decimals, v.val);
  int16_t wv = bigW(g, buf);
  int16_t wu = v.unit[0] ? smallW(v.unit) + 4 : 0;
  int16_t x = (W - wv - wu) / 2;
  big(g, x, 42, buf);
  if (wu) small(g, x + wv + 4, 35, v.unit);

  // Position within the allowed range
  float f = (v.hi > v.lo) ? (v.val - v.lo) / (v.hi - v.lo) : 0;
  if (f < 0) f = 0;
  if (f > 1) f = 1;
  g.drawRoundRect(14, 47, 100, 5, 2, ON);
  int16_t fw = (int16_t)lroundf(f * 96);
  if (fw > 0) g.fillRect(16, 49, fw, 1, ON);
  g.fillRect(14 + 2 + fw - 1, 46, 3, 7, ON);   // slider

  smallCenter(g, 56, tx(v.idx >= v.n - 1 ? Txt::MENU_SAVE : Txt::MENU_NEXT));
}

}  // namespace UiDraw
