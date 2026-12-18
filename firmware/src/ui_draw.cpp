// ============================================================
// ui_draw.cpp — Bildschirmaufbau (128x64, einfarbig)
//
//  Hauptbildschirm
//   ┌──────────────────────────────┐
//   │(AKTIV)            • [EN][ARC]│  Statusfeld; gefüllt, wenn der THC eingreift
//   │SOLL           ┊ IST          │
//   │       128.0   ┊       129.4  │  große Ziffern; Soll invertiert beim Drehen
//   │(─────────┃▬▬▬▬──────────────)│  Abweichung Ist−Soll (±10 V), Totband-Marken
//   │▲ +1.25 mm           1850 mm/s│  Z-Auslenkung, XY-Geschwindigkeit
//   └──────────────────────────────┘
// ============================================================
#include "ui_draw.h"
#include <Adafruit_GFX.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

namespace UiDraw {

static constexpr uint16_t ON = 1, OFF = 0;
static constexpr int16_t W = 128;

// ---- Text-Helfer ------------------------------------------------------
static int16_t smallW(const char* s) { size_t n = strlen(s); return n ? (int16_t)(6 * n - 1) : 0; }

static void small(Adafruit_GFX& g, int16_t x, int16_t y, const char* s, uint16_t c = ON) {
  g.setFont(nullptr);
  g.setTextSize(1);
  g.setTextColor(c);            // transparent: funktioniert auch auf gefüllten Flächen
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

// Abgerundetes Feld mit kleiner Schrift, gefüllt oder als Rahmen. Gibt die Breite zurück.
static int16_t pill(Adafruit_GFX& g, int16_t x, int16_t y, const char* s, bool filled) {
  int16_t w = smallW(s) + 7;
  if (filled) { g.fillRoundRect(x, y, w, 11, 3, ON); small(g, x + 4, y + 2, s, OFF); }
  else        { g.drawRoundRect(x, y, w, 11, 3, ON); small(g, x + 4, y + 2, s, ON); }
  return w;
}

static void dottedV(Adafruit_GFX& g, int16_t x, int16_t y0, int16_t y1) {
  for (int16_t y = y0; y <= y1; y += 2) g.drawPixel(x, y, ON);
}

// ---- Startbild --------------------------------------------------------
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
  smallCenter(g, 41, "Plasma-Hoehenregelung");
  smallCenter(g, 53, "ESP32 / Powermax 45");
}

// ---- Hauptbildschirm --------------------------------------------------
void mainScreen(Adafruit_GFX& g, const MainView& v) {
  char buf[24];
  g.setTextWrap(false);
  g.fillScreen(OFF);

  // Kopfzeile: Zustand links, Eingänge rechts
  pill(g, 0, 0, v.state, v.thcEngaged);
  int16_t xArc = W - (smallW("ARC") + 7);
  int16_t xEn  = xArc - 3 - (smallW("EN") + 7);
  pill(g, xArc, 0, "ARC", v.arcOn);
  pill(g, xEn,  0, "EN",  v.enOn);
  if (v.savePending) g.fillCircle(xEn - 6, 5, 2, ON);     // Punkt: wird gespeichert

  // Beschriftung
  small(g, 0, 15, "SOLL");
  small(g, 67, 15, "IST");
  if (!v.adcOk && v.blink) small(g, 67 + smallW("IST") + 6, 15, "ADC!");
  dottedV(g, 63, 15, 41);

  // Sollwert (invertiert, solange am Knopf gedreht wird)
  snprintf(buf, sizeof buf, "%.1f", v.soll);
  if (v.editing) {
    g.fillRoundRect(0, 22, 61, 21, 3, ON);
    big(g, 58 - bigW(g, buf), 40, buf, OFF);
  } else {
    big(g, 58 - bigW(g, buf), 40, buf);
  }

  // Istwert
  if (v.adcOk) snprintf(buf, sizeof buf, "%.1f", v.ist);
  else         snprintf(buf, sizeof buf, "--.-");
  big(g, 126 - bigW(g, buf), 40, buf);

  if (v.muxFault) {
    // Verriegelter Fehler: ersetzt Balken und Fußzeile
    g.fillRoundRect(0, 44, W, 20, 3, ON);
    smallCenter(g, 46, v.lostMm != 0.0f ? "MUX-FEHLER: Z NEU REF" : "MUX-FEHLER", OFF);
    smallCenter(g, 55, "Taste 2 s halten", OFF);
    return;
  }

  // Abweichungsbalken Ist - Soll, ±10 V über die halbe Breite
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

  // Fußzeile: Z-Auslenkung mit Richtungspfeil, XY-Geschwindigkeit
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

// ---- Einstellmenü -----------------------------------------------------
void menuScreen(Adafruit_GFX& g, const MenuView& v) {
  char buf[24];
  g.setTextWrap(false);
  g.fillScreen(OFF);

  // Kopfzeile
  g.fillRoundRect(0, 0, W, 11, 3, ON);
  small(g, 4, 2, "EINSTELLUNGEN", OFF);
  snprintf(buf, sizeof buf, "%d/%d", v.idx + 1, v.n);
  small(g, W - 4 - smallW(buf), 2, buf, OFF);

  // Name, Wert mit Einheit
  smallCenter(g, 16, v.name);
  snprintf(buf, sizeof buf, "%.*f", v.decimals, v.val);
  int16_t wv = bigW(g, buf);
  int16_t wu = v.unit[0] ? smallW(v.unit) + 4 : 0;
  int16_t x = (W - wv - wu) / 2;
  big(g, x, 42, buf);
  if (wu) small(g, x + wv + 4, 35, v.unit);

  // Lage im erlaubten Bereich
  float f = (v.hi > v.lo) ? (v.val - v.lo) / (v.hi - v.lo) : 0;
  if (f < 0) f = 0;
  if (f > 1) f = 1;
  g.drawRoundRect(14, 47, 100, 5, 2, ON);
  int16_t fw = (int16_t)lroundf(f * 96);
  if (fw > 0) g.fillRect(16, 49, fw, 1, ON);
  g.fillRect(14 + 2 + fw - 1, 46, 3, 7, ON);   // Schieber

  smallCenter(g, 56, v.idx >= v.n - 1 ? "Druecken: speichern" : "Druecken: weiter");
}

}  // namespace UiDraw
