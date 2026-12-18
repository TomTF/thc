// ============================================================
// texts.cpp — text table and current language (see texts.h)
// ============================================================
#include "texts.h"
#include <ctype.h>
#include <string.h>

namespace {

struct Entry { uint8_t maxChars; const char* text[2]; };

const Entry kTexts[Txt::COUNT] = {
#define THC_TEXT_ENTRY(id, maxChars, de, en) {maxChars, {de, en}},
  THC_TEXTS(THC_TEXT_ENTRY)
#undef THC_TEXT_ENTRY
};

// Written on core 1 (setup, menu, serial, WebSocket "set"), read on both cores.
volatile uint8_t sLang = DEFAULT_LANG;

bool same(const char* a, const char* b) {
  for (; *a && *b; a++, b++)
    if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
  return *a == *b;
}

}  // namespace

namespace Texts {

void setLang(Lang l) { sLang = (uint8_t)l <= 1 ? (uint8_t)l : DEFAULT_LANG; }
Lang lang() { return (Lang)sLang; }
const char* code(Lang l) { return l == Lang::DE ? "de" : "en"; }
const char* name(Lang l) { return l == Lang::DE ? "Deutsch" : "English"; }

bool parseLang(const char* s, Lang& out) {
  if (same(s, "de") || same(s, "deutsch") || same(s, "german")) { out = Lang::DE; return true; }
  if (same(s, "en") || same(s, "englisch") || same(s, "english")) { out = Lang::EN; return true; }
  return false;
}

const char* get(Lang l, Txt::Id id) {
  if (id >= Txt::COUNT) return "";
  return kTexts[id].text[(uint8_t)l <= 1 ? (uint8_t)l : 1];
}

int maxChars(Txt::Id id) { return id < Txt::COUNT ? kTexts[id].maxChars : 0; }

}  // namespace Texts

const char* tx(Txt::Id id) { return Texts::get((Lang)sLang, id); }
