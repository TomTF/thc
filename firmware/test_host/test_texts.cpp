// ============================================================
// PC test of the device texts (texts.h) and the serial console commands
// (console.cpp). Build + run: see run_tests.sh
//
// Texts: every OLED text fits its space in both languages, is plain ASCII,
// both languages use the same printf placeholders, and no WebSocket text
// contains characters that would break the JSON.
// ============================================================
#include <cstdio>
#include <cstring>
#include <string>
#include "console.h"
#include "texts.h"

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { checks++; if (!(cond)) { failures++; printf("  FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const char* const kNames[] = {
#define THC_TEXT_NAME(id, maxChars, de, en) #id,
  THC_TEXTS(THC_TEXT_NAME)
#undef THC_TEXT_NAME
};

// printf placeholders of a text, e.g. "%d%d%s"
static std::string placeholders(const char* s) {
  std::string out;
  for (const char* p = s; *p; p++) {
    if (*p != '%') continue;
    if (p[1] == '%') { p++; continue; }
    const char* q = p + 1;
    while (*q && !strchr("diouxXeEfgGcsp", *q)) q++;
    out.append(p, q - p + (*q ? 1 : 0));
    if (!*q) break;
    p = q;
  }
  return out;
}

static bool ascii(const char* s) {
  for (; *s; s++)
    if ((unsigned char)*s < 0x20 || (unsigned char)*s > 0x7e) return false;
  return true;
}

static void textTable() {
  int widest[2] = {0, 0};
  for (int i = 0; i < Txt::COUNT; i++) {
    Txt::Id id = (Txt::Id)i;
    const char* de = Texts::get(Lang::DE, id);
    const char* en = Texts::get(Lang::EN, id);
    CHECK(de && en && *de && *en, "%s: text missing", kNames[i]);
    if (!de || !en) continue;
    CHECK(placeholders(de) == placeholders(en), "%s: placeholders differ (de \"%s\", en \"%s\")", kNames[i],
          placeholders(de).c_str(), placeholders(en).c_str());
    int max = Texts::maxChars(id);
    if (max > 0) {
      CHECK((int)strlen(de) <= max, "%s: German \"%s\" has %d characters, room for %d", kNames[i], de, (int)strlen(de), max);
      CHECK((int)strlen(en) <= max, "%s: English \"%s\" has %d characters, room for %d", kNames[i], en, (int)strlen(en), max);
      CHECK(ascii(de) && ascii(en), "%s: OLED text not plain ASCII", kNames[i]);
    }
    if (!strncmp(kNames[i], "E_", 2)) {
      CHECK(!strpbrk(de, "\"\\") && !strpbrk(en, "\"\\"), "%s: '\"' or '\\' would break the JSON", kNames[i]);
    }
    if (!strncmp(kNames[i], "ST_", 3)) {
      if ((int)strlen(de) > widest[0]) widest[0] = (int)strlen(de);
      if ((int)strlen(en) > widest[1]) widest[1] = (int)strlen(en);
    }
  }
  printf("   %d texts, longest state name: de %d, en %d characters (room for 11)\n", (int)Txt::COUNT, widest[0], widest[1]);
}

static void language() {
  Lang l = Lang::DE;
  CHECK(Texts::parseLang("en", l) && l == Lang::EN, "parseLang en");
  CHECK(Texts::parseLang("Deutsch", l) && l == Lang::DE, "parseLang Deutsch");
  CHECK(Texts::parseLang("ENGLISH", l) && l == Lang::EN, "parseLang ENGLISH");
  CHECK(!Texts::parseLang("fr", l) && !Texts::parseLang("", l), "parseLang rejects fr and empty");
  CHECK(DEFAULT_LANG == (uint8_t)Lang::EN || DEFAULT_LANG == (uint8_t)Lang::DE, "build default is de or en");
  Texts::setLang(Lang::DE);
  CHECK(!strcmp(tx(Txt::ST_RETRACT), "RUECKZUG") && !strcmp(tx(Txt::MENU_TITLE), "EINSTELLUNGEN"), "German texts");
  Texts::setLang(Lang::EN);
  CHECK(!strcmp(tx(Txt::ST_RETRACT), "RETRACT") && !strcmp(tx(Txt::MENU_TITLE), "SETTINGS"), "English texts");
  CHECK(!strcmp(tx(Txt::M_LANG), "Sprache/Language") && !strcmp(Texts::get(Lang::DE, Txt::M_LANG), "Sprache/Language"),
        "language item has the same name in both languages");
}

static void console() {
  using namespace Console;
  struct Case { const char* line; Cmd cmd; };
  const Case cases[] = {
    {"",               Cmd::NONE},
    {"   ",            Cmd::NONE},
    {"help",           Cmd::HELP},
    {"hilfe",          Cmd::HELP},
    {"?",              Cmd::HELP},
    {"HELP",           Cmd::HELP},
    {"wifi",           Cmd::WIFI_STATUS},
    {"wifi   ",        Cmd::WIFI_STATUS},
    {"wlan",           Cmd::WIFI_STATUS},
    {"wifi aus",       Cmd::WIFI_CLEAR},
    {"wifi off",       Cmd::WIFI_CLEAR},
    {"WiFi Off ",      Cmd::WIFI_CLEAR},
    {"wifi \"",        Cmd::WIFI_USAGE},
    {"wifi \"\" pw",   Cmd::WIFI_USAGE},
    {"lang",           Cmd::LANG_SHOW},
    {"sprache",        Cmd::LANG_SHOW},
    {"lang de",        Cmd::LANG_SET},
    {"sprache en",     Cmd::LANG_SET},
    {"Sprache Deutsch", Cmd::LANG_SET},
    {"lang fr",        Cmd::LANG_USAGE},
    {"lang de en",     Cmd::LANG_USAGE},
    {"wifixyz",        Cmd::UNKNOWN},
    {"reboot",         Cmd::UNKNOWN},
  };
  for (const Case& c : cases) {
    Command r = parse(c.line);
    CHECK(r.cmd == c.cmd, "console \"%s\": %d instead of %d", c.line, (int)r.cmd, (int)c.cmd);
  }
  Command r = parse("wifi MyNet secret pass");
  CHECK(r.cmd == Cmd::WIFI_SET && !strcmp(r.ssid, "MyNet") && !strcmp(r.pass, "secret pass"), "wifi name password: '%s' '%s'", r.ssid, r.pass);
  r = parse("wifi \"My Net\" pw1");
  CHECK(r.cmd == Cmd::WIFI_SET && !strcmp(r.ssid, "My Net") && !strcmp(r.pass, "pw1"), "wifi quoted name: '%s' '%s'", r.ssid, r.pass);
  r = parse("wifi off secret");
  CHECK(r.cmd == Cmd::WIFI_SET && !strcmp(r.ssid, "off") && !strcmp(r.pass, "secret"), "network named off with a password");
  r = parse("wifi \"aus\"");
  CHECK(r.cmd == Cmd::WIFI_SET && !strcmp(r.ssid, "aus") && !r.pass[0], "quoted \"aus\" is a network name");
  r = parse("wifi OpenNet");
  CHECK(r.cmd == Cmd::WIFI_SET && !strcmp(r.ssid, "OpenNet") && !r.pass[0], "open network without password");
  r = parse("lang de");
  CHECK(r.lang == Lang::DE, "lang de -> DE");
  r = parse("sprache EN");
  CHECK(r.lang == Lang::EN, "sprache EN -> EN");
  r = parse("wifi 0123456789012345678901234567890123456789 pw");
  CHECK(r.cmd == Cmd::WIFI_SET && strlen(r.ssid) == 32 && !strcmp(r.pass, "pw"), "overlong name cut to 32 characters");
}

int main() {
  textTable();
  language();
  console();
  printf("Texts and console: %d checks, %d failures\n", checks, failures);
  return failures ? 1 : 0;
}
