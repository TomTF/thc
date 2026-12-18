// ============================================================
// remote.h — remote access from Kerf (WiFi): status as JSON, change settings
//
// No hardware access, so the PC test (test_host) can check it.
// The network itself (WiFi, WebSocket, mDNS) lives in net.cpp.
//
// Protocol (WebSocket ws://thc-plasma.local:81/, text messages, flat JSON):
//   THC -> Kerf, 10x per second:
//     {"type":"status","state":"AKTIV","code":3,"hold":"","volts":118.4,"target":120.0,
//      "offset":0.42,"en":1,"arc":1,"adc":1,"mux":0,"lost":0.00,"dvdt":3,"vxy":41.2,"rssi":-58,"up":123456}
//   Kerf -> THC:
//     {"cmd":"get","id":7}
//     {"cmd":"set","id":8,"targetVolts":128.5,"pierceDelayMs":500}
//   THC -> Kerf, reply:
//     {"type":"settings","id":8,"ok":1,"targetVolts":128.5,...}
//     {"type":"settings","id":8,"ok":0,"error":"THC ist nicht aus"}
//
// Settings are only accepted in state AUS (off, PASSTHROUGH) and with the menu
// closed; they are range-checked and then saved to NVS.
// ============================================================
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "thc_settings.h"

namespace Remote {

// Maximum number of keys in one message.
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

// Parses a flat JSON object (strings and numbers, no nesting).
// false for anything that does not fit.
bool parse(const char* json, Message& out);

// Sets one value in `s`. Unknown key or value outside the
// allowed range: false, with the reason in `err`.
bool setValue(ThcSettings& s, const char* key, float value, const char*& err);

// Applies all values of a "set" message to a copy; only if all of them
// are valid does the copy end up in `s`. Keys "cmd" and "id" are skipped.
bool applySet(ThcSettings& s, const Message& m, const char*& err);

struct Status {
  const char* state;    // display name, e.g. "AKTIV" or "HOLD EN"
  uint8_t code;         // ThcState as a number
  const char* hold;     // hold reason ("" if none)
  float volts, target, offset, lost, dvdt, vxy;
  bool en, arc, adc, mux;
  int rssi;
  uint32_t uptimeMs;
};

// Writes the status message; returns: length (or >= n if the buffer is too short).
int formatStatus(char* buf, size_t n, const Status& st);

// Reply to get/set: ok with all settings, otherwise error text.
int formatSettings(char* buf, size_t n, long id, const ThcSettings& s, const char* err);

}  // namespace Remote
