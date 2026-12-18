// ============================================================
// console.h — commands of the serial console (115200 baud, line ending LF)
//
//   wifi                              show the Wi-Fi status
//   wifi <name> <password>            store credentials, restart
//   wifi "name with spaces" <password>
//   wifi off | wifi aus               delete credentials, Wi-Fi off
//   lang | sprache                    show the language
//   lang de|en | sprache de|en        set the language
//   help | hilfe | ?                  list the commands
//
// German and English command words are both accepted, in any case.
// Only parsing lives here (no hardware access, checked in test_host);
// main.cpp carries the commands out.
// ============================================================
#pragma once
#include "texts.h"

namespace Console {

enum class Cmd : uint8_t {
  NONE,          // empty line
  UNKNOWN,
  HELP,
  WIFI_STATUS,
  WIFI_CLEAR,
  WIFI_SET,      // ssid/pass filled in
  WIFI_USAGE,    // "wifi" with something unusable
  LANG_SHOW,
  LANG_SET,      // lang filled in
  LANG_USAGE,    // unknown language
};

struct Command {
  Cmd  cmd = Cmd::NONE;
  char ssid[33] = {0};
  char pass[65] = {0};
  Lang lang = Lang::EN;
};

Command parse(const char* line);

}  // namespace Console
