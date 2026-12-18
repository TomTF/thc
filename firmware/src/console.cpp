// ============================================================
// console.cpp — parsing of the serial console commands (see console.h)
// ============================================================
#include "console.h"
#include <ctype.h>
#include <string.h>

namespace Console {

namespace {

const char* skipSpaces(const char* p) {
  while (*p == ' ' || *p == '\t') p++;
  return p;
}

// Next word (up to a space) into out; returns the position after it.
const char* word(const char* p, char* out, size_t cap) {
  size_t i = 0;
  while (*p && *p != ' ' && *p != '\t') {
    if (i + 1 < cap) out[i++] = (char)tolower((unsigned char)*p);
    p++;
  }
  out[i] = 0;
  return p;
}

bool is(const char* w, const char* a, const char* b = nullptr, const char* c = nullptr) {
  return !strcmp(w, a) || (b && !strcmp(w, b)) || (c && !strcmp(w, c));
}

void parseWifi(const char* p, Command& c) {
  p = skipSpaces(p);
  if (!*p) { c.cmd = Cmd::WIFI_STATUS; return; }
  size_t i = 0;
  if (*p == '"') {
    // Quoted: always a network name, even "off" or "aus".
    p++;
    for (; *p && *p != '"'; p++)
      if (i < sizeof c.ssid - 1) c.ssid[i++] = *p;   // longer names are cut to 32 characters
    if (*p != '"') { c.cmd = Cmd::WIFI_USAGE; c.ssid[0] = 0; return; }
    p++;
  } else {
    char w[8];
    const char* rest = word(p, w, sizeof w);
    if (is(w, "off", "aus") && !*skipSpaces(rest)) { c.cmd = Cmd::WIFI_CLEAR; return; }
    for (; *p && *p != ' ' && *p != '\t'; p++)
      if (i < sizeof c.ssid - 1) c.ssid[i++] = *p;
  }
  c.ssid[i] = 0;
  p = skipSpaces(p);
  strncpy(c.pass, p, sizeof c.pass - 1);
  c.pass[sizeof c.pass - 1] = 0;   // the rest of the line, spaces included
  c.cmd = c.ssid[0] ? Cmd::WIFI_SET : Cmd::WIFI_USAGE;
}

}  // namespace

Command parse(const char* line) {
  Command c;
  const char* p = skipSpaces(line);
  if (!*p) return c;
  char w[12];
  p = word(p, w, sizeof w);
  if (is(w, "wifi", "wlan")) {
    parseWifi(p, c);
  } else if (is(w, "lang", "sprache", "language")) {
    char arg[12];
    p = skipSpaces(p);
    const char* rest = word(p, arg, sizeof arg);
    if (!arg[0])                                          c.cmd = Cmd::LANG_SHOW;
    else if (*skipSpaces(rest) || !Texts::parseLang(arg, c.lang)) c.cmd = Cmd::LANG_USAGE;
    else                                                  c.cmd = Cmd::LANG_SET;
  } else if (is(w, "help", "hilfe", "?")) {
    c.cmd = Cmd::HELP;
  } else {
    c.cmd = Cmd::UNKNOWN;
  }
  return c;
}

}  // namespace Console
