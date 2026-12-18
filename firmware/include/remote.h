// ============================================================
// remote.h — Fernzugriff aus Kerf (WLAN): Status als JSON, Einstellungen setzen
//
// Ohne Hardwarezugriff, damit der PC-Test (test_host) es prüfen kann.
// Das Netz selbst (WLAN, WebSocket, mDNS) steckt in net.cpp.
//
// Protokoll (WebSocket ws://thc-plasma.local:81/, Textnachrichten, flaches JSON):
//   THC -> Kerf, 10x pro Sekunde:
//     {"type":"status","state":"AKTIV","code":3,"hold":"","volts":118.4,"target":120.0,
//      "offset":0.42,"en":1,"arc":1,"adc":1,"mux":0,"lost":0.00,"dvdt":3,"vxy":41.2,"rssi":-58,"up":123456}
//   Kerf -> THC:
//     {"cmd":"get","id":7}
//     {"cmd":"set","id":8,"targetVolts":128.5,"pierceDelayMs":500}
//   THC -> Kerf, Antwort:
//     {"type":"settings","id":8,"ok":1,"targetVolts":128.5,...}
//     {"type":"settings","id":8,"ok":0,"error":"THC ist nicht aus"}
//
// Einstellungen werden nur im Zustand AUS (PASSTHROUGH) und bei geschlossenem
// Menü übernommen, plausibilisiert und danach im NVS gespeichert.
// ============================================================
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "thc_settings.h"

namespace Remote {

// Größte Zahl Schlüssel in einer Nachricht.
constexpr int MAX_FIELDS = 16;
constexpr int KEY_LEN = 24;
constexpr int STR_LEN = 32;

struct Field {
  char key[KEY_LEN];
  bool isNumber;
  float num;
  char str[STR_LEN];
};

struct Message {
  int n = 0;
  Field f[MAX_FIELDS];
  const Field* get(const char* key) const;
};

// Liest ein flaches JSON-Objekt (Strings und Zahlen, keine Verschachtelung).
// false bei allem, was nicht dazu passt.
bool parse(const char* json, Message& out);

// Setzt einen Wert in `s`. Unbekannter Schlüssel oder Wert außerhalb des
// zulässigen Bereichs: false und Grund in `err`.
bool setValue(ThcSettings& s, const char* key, float value, const char*& err);

// Wendet alle Werte einer "set"-Nachricht auf eine Kopie an; nur wenn alle
// gültig sind, landet die Kopie in `s`. Schlüssel "cmd" und "id" werden übersprungen.
bool applySet(ThcSettings& s, const Message& m, const char*& err);

struct Status {
  const char* state;    // Anzeigename, z. B. "AKTIV" oder "HOLD EN"
  uint8_t code;         // ThcState als Zahl
  const char* hold;     // Hold-Grund ("" wenn keiner)
  float volts, target, offset, lost, dvdt, vxy;
  bool en, arc, adc, mux;
  int rssi;
  uint32_t uptimeMs;
};

// Schreibt die Statusnachricht; Rückgabe: Länge (oder >= n, wenn zu kurz).
int formatStatus(char* buf, size_t n, const Status& st);

// Antwort auf get/set: ok mit allen Einstellungen, sonst Fehlertext.
int formatSettings(char* buf, size_t n, long id, const ThcSettings& s, const char* err);

}  // namespace Remote
