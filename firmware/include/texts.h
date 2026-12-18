// ============================================================
// texts.h — every text the device shows or sends, in German and English
//
// One line per text: id, the most characters it may have on the OLED,
// German, English. 0 = not on the OLED (serial console, WebSocket).
// The OLED limits come from the layout in ui_draw.cpp (built-in font,
// 6 px per character); test_host/test_texts.cpp checks them, and checks
// that both languages use the same printf placeholders.
//
// OLED texts are plain ASCII (the built-in font has no umlauts), hence
// "RUECKZUG" and "Druecken". WebSocket texts must not contain '"' or '\'
// (they go into JSON unescaped).
//
// The language is a setting (ThcSettings::lang, NVS key "lang"). A device
// without that key starts in the build default: -DTHC_DEFAULT_LANG=en or de
// in platformio.ini.
// ============================================================
#pragma once
#include <stdint.h>

enum class Lang : uint8_t { DE = 0, EN = 1 };

#define THC_LANG_de 0
#define THC_LANG_en 1
#ifndef THC_DEFAULT_LANG
#define THC_DEFAULT_LANG en
#endif
#define THC_LANG_ID_(x) THC_LANG_##x
#define THC_LANG_ID(x) THC_LANG_ID_(x)
// A value other than de or en fails here ("THC_LANG_xx was not declared").
constexpr uint8_t DEFAULT_LANG = THC_LANG_ID(THC_DEFAULT_LANG);

// clang-format off
#define THC_TEXTS(X) \
  /* ---- State names: OLED status field (max. 11) and "state" in the WebSocket status ---- */ \
  X(ST_OFF,          11, "AUS",        "OFF") \
  X(ST_WAIT_ARC,     11, "WARTE ARC",  "WAIT ARC") \
  X(ST_PIERCE,       11, "PIERCE",     "PIERCE") \
  X(ST_ACTIVE,       11, "AKTIV",      "ACTIVE") \
  X(ST_RETRACT,      11, "RUECKZUG",   "RETRACT") \
  X(ST_HOLD,         11, "HOLD",       "HOLD") \
  X(ST_HOLD_EN,      11, "HOLD EN",    "HOLD EN") \
  X(ST_HOLD_DIVE,    11, "HOLD DIVE",  "HOLD DIVE") \
  X(ST_HOLD_CORNER,  11, "HOLD ECKE",  "HOLD CORNER") \
  X(ST_HOLD_VOLT,    11, "HOLD SPG",   "HOLD VOLT") \
  X(ST_HOLD_ADC,     11, "HOLD ADC",   "HOLD ADC") \
  /* ---- OLED: splash, main screen, menu ---- */ \
  X(SPLASH_LINE,     21, "Plasma-Hoehenregelung", "Plasma height control") \
  X(LBL_TARGET,      10, "SOLL",       "SET V") \
  X(LBL_ACTUAL,       5, "IST",        "ARC V") \
  X(MUX_FAULT,       21, "MUX-FEHLER", "MUX FAULT") \
  X(MUX_FAULT_REREF, 21, "MUX-FEHLER: Z NEU REF", "MUX FAULT: REHOME Z") \
  X(HOLD_BUTTON,     21, "Taste 2 s halten", "Hold button 2 s") \
  X(MENU_TITLE,      14, "EINSTELLUNGEN", "SETTINGS") \
  X(MENU_NEXT,       21, "Druecken: weiter", "Press: next") \
  X(MENU_SAVE,       21, "Druecken: speichern", "Press: save") \
  X(M_DEADBAND,      21, "Totband",      "Deadband") \
  X(M_GAIN,          21, "Gain",         "Gain") \
  X(M_VMAX,          21, "Vmax",         "Vmax") \
  X(M_ACCEL,         21, "Beschleunigung", "Acceleration") \
  X(M_ZRAPID,        21, "Z-Eilgang",    "Z rapid") \
  X(M_SPMM_Z,        21, "Steps/mm Z",   "Steps/mm Z") \
  X(M_MAX_UP,        21, "Max. hoch",    "Max. up") \
  X(M_MAX_DOWN,      21, "Max. runter",  "Max. down") \
  X(M_PIERCE,        21, "Pierce-Zeit",  "Pierce time") \
  X(M_VSCALE,        21, "V-Skalierung", "V scale") \
  X(M_VOFFSET,       21, "V-Offset",     "V offset") \
  X(M_ANTIDIVE,      21, "Anti-Dive",    "Anti-dive") \
  X(M_SPMM_XY,       21, "Steps/mm XY",  "Steps/mm XY") \
  X(M_CORNER,        21, "Ecke",         "Corner") \
  X(M_LANG,          21, "Sprache/Language", "Sprache/Language") \
  /* ---- Serial console ---- */ \
  X(I2C_SCAN,         0, "I2C-Bus 0 (Display): Ruhepegel SDA=%d SCL=%d, Teilnehmer:", \
                         "I2C bus 0 (display): idle level SDA=%d SCL=%d, devices:") \
  X(I2C_NONE,         0, " keine", " none") \
  X(I2C_STUCK,        0, "FEHLER: I2C-Leitung liegt auf LOW (Kurzschluss nach GND oder Display ohne Versorgung)", \
                         "ERROR: an I2C line is stuck LOW (short to GND, or the display has no power)") \
  X(OLED_MISSING,     0, "FEHLER: OLED nicht gefunden (0x3C/0x3D)!", "ERROR: OLED not found (0x3C/0x3D)!") \
  X(ADS_MISSING,      0, "FEHLER: ADS1115 nicht gefunden (I2C-Bus 1, 0x48)!", "ERROR: ADS1115 not found (I2C bus 1, 0x48)!") \
  X(WDT_ADD,          0, "FEHLER: Task-Watchdog nicht aktiv!", "ERROR: task watchdog not active!") \
  X(WDT_INIT,         0, "FEHLER: Task-Watchdog-Init", "ERROR: task watchdog init failed") \
  X(READY,            0, "ESP32-THC bereit. 'hilfe' zeigt die Befehle.", "ESP32-THC ready. 'help' lists the commands.") \
  X(Z_LOST,           0, "WARNUNG: Z-Position weicht um %.2f mm von FluidNC ab - neu referenzieren!\n", \
                         "WARNING: Z position differs from FluidNC by %.2f mm - re-reference Z!\n") \
  X(FN_DELTA,         0, "FEHLER: FluidNC-Z-Delta %ld unplausibel\n", "ERROR: implausible FluidNC Z delta %ld\n") \
  X(MUX_READBACK,     0, "FEHLER: Mux-Rücklesen LOW bei THC-Betrieb", "ERROR: mux readback LOW while the THC drives Z") \
  X(MUX_SWITCH,       0, "FEHLER: Mux-Umschaltung nicht rücklesbar (R12/R14/U2 prüfen)", \
                         "ERROR: mux switchover not confirmed by the readback (check R12/R14/U2)") \
  X(WIFI_CONNECTED,   0, "WLAN verbunden: %s (%s), ws://%s.local:%u/\n", "Wi-Fi connected: %s (%s), ws://%s.local:%u/\n") \
  X(WIFI_NO_CREDS,    0, "WLAN aus (keine Zugangsdaten). Einrichten: wifi <Name> <Passwort>", \
                         "Wi-Fi off (no credentials). Set up with: wifi <name> <password>") \
  X(WIFI_STATUS,      0, "WLAN: %s, Name \"%s\"%s\n", "Wi-Fi: %s, name \"%s\"%s\n") \
  X(WIFI_ST_ONLINE,   0, "verbunden", "connected") \
  X(WIFI_ST_OFFLINE,  0, "nicht verbunden", "not connected") \
  X(WIFI_ST_OFF,      0, "aus", "off") \
  X(WIFI_USAGE,       0, "Aufruf: wifi <Name> <Passwort>", "Usage: wifi <name> <password>") \
  X(ONLY_WHEN_OFF,    0, "Nur bei THC aus (kein Schnitt).", "Only while the THC is off (no cut running).") \
  X(WIFI_SAVED,       0, "Gespeichert. Neustart …", "Saved. Restarting …") \
  X(WIFI_CLEARED,     0, "WLAN-Zugangsdaten gelöscht. Neustart …", "Wi-Fi credentials deleted. Restarting …") \
  X(LANG_SHOW,        0, "Sprache: %s\n", "Language: %s\n") \
  X(LANG_USAGE,       0, "Aufruf: sprache de|en", "Usage: lang de|en") \
  X(LANG_MENU_OPEN,   0, "Erst das Menü am THC schließen.", "Close the menu on the THC first.") \
  X(UNKNOWN_CMD,      0, "Unbekannter Befehl. 'hilfe' zeigt die Befehle.", "Unknown command. 'help' lists the commands.") \
  X(HELP,             0, \
    "Befehle (115200 Baud, Zeilenende LF):\n" \
    "  wifi                       WLAN-Status anzeigen\n" \
    "  wifi <Name> <Passwort>     Zugangsdaten speichern, dann Neustart\n" \
    "  wifi \"Name mit Leerzeichen\" <Passwort>\n" \
    "  wifi aus                   Zugangsdaten löschen, WLAN aus\n" \
    "  sprache                    Sprache anzeigen\n" \
    "  sprache de|en              Sprache einstellen\n" \
    "  hilfe                      diese Liste\n" \
    "Die englischen Wörter gehen auch: wifi off, lang, help.\n", \
    "Commands (115200 baud, line ending LF):\n" \
    "  wifi                       show the Wi-Fi status\n" \
    "  wifi <name> <password>     store the credentials, then restart\n" \
    "  wifi \"name with spaces\" <password>\n" \
    "  wifi off                   delete the credentials, Wi-Fi off\n" \
    "  lang                       show the language\n" \
    "  lang de|en                 set the language\n" \
    "  help                       this list\n" \
    "The German words work too: wifi aus, sprache, hilfe.\n") \
  /* ---- WebSocket error texts ("error" in the reply; shown by Kerf as they are) ---- */ \
  X(E_TOO_LONG,       0, "Nachricht zu lang", "message too long") \
  X(E_BUSY,           0, "THC beschäftigt, bitte gleich nochmal", "THC busy, please try again") \
  X(E_UNREADABLE,     0, "Nachricht nicht lesbar", "message not readable") \
  X(E_NO_CMD,         0, "cmd fehlt", "cmd missing") \
  X(E_NOT_OFF,        0, "THC ist nicht aus (nur ohne Schnitt einstellbar)", "THC is not off (settings only without a cut)") \
  X(E_MENU_OPEN,      0, "Menü am THC ist offen", "menu on the THC is open") \
  X(E_UNKNOWN_CMD,    0, "unbekannter Befehl", "unknown command") \
  X(E_UNKNOWN_KEY,    0, "unbekannte oder gesperrte Einstellung", "unknown or locked setting") \
  X(E_RANGE,          0, "Wert außerhalb des zulässigen Bereichs", "value outside the allowed range") \
  X(E_NOT_NUMBER,     0, "Wert ist keine Zahl", "value is not a number") \
  X(E_NO_VALUES,      0, "keine Werte", "no values") \
  X(E_BAD_LANG,       0, "unbekannte Sprache (de oder en)", "unknown language (de or en)")
// clang-format on

namespace Txt {
enum Id : uint16_t {
#define THC_TEXT_ID(id, maxChars, de, en) id,
  THC_TEXTS(THC_TEXT_ID)
#undef THC_TEXT_ID
  COUNT
};
}  // namespace Txt

namespace Texts {

void setLang(Lang l);
Lang lang();
const char* code(Lang l);      // "de" / "en"
const char* name(Lang l);      // "Deutsch" / "English" (each in its own language)
// "de", "deutsch", "german", "en", "englisch", "english" (any case) -> true
bool parseLang(const char* s, Lang& out);

const char* get(Lang l, Txt::Id id);  // for tests
int maxChars(Txt::Id id);             // OLED limit, 0 = none

}  // namespace Texts

// Text in the current device language.
const char* tx(Txt::Id id);
