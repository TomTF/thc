// ============================================================
// remote.cpp — protocol for remote access (see remote.h)
// ============================================================
#include "remote.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "texts.h"

namespace Remote {

// Settable over the network: process values only. Calibration (steps/mm,
// voltage scaling, acceleration) stays on the knob, so that a
// wrong value from the app does not mess up the mechanics.
struct Range { const char* key; float lo, hi; };
static const Range kRanges[] = {
  {"targetVolts",   50.0f,  220.0f},
  {"deadbandVolts", 0.2f,   10.0f},
  {"gain",          0.05f,  2.0f},
  {"maxSpeed",      1.0f,   50.0f},
  {"pierceDelayMs", 0.0f,   5000.0f},
  {"maxOffsetMm",   1.0f,   30.0f},
  {"maxDownMm",     0.5f,   10.0f},
  {"antiDiveDvDt",  5.0f,   500.0f},
  {"cornerPct",     0.0f,   100.0f},
};

const Field* Message::get(const char* key) const {
  for (int i = 0; i < n; i++)
    if (strcmp(f[i].key, key) == 0) return &f[i];
  return nullptr;
}

static const char* skipWs(const char* p) {
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
  return p;
}

// Reads "…" without escapes (which the protocol does not need) into out.
static const char* readString(const char* p, char* out, size_t cap) {
  if (*p != '"') return nullptr;
  p++;
  size_t len = 0;
  while (*p && *p != '"') {
    if (*p == '\\') return nullptr;
    if (len + 1 >= cap) return nullptr;
    out[len++] = *p++;
  }
  if (*p != '"') return nullptr;
  out[len] = 0;
  return p + 1;
}

bool parse(const char* json, Message& out) {
  out.n = 0;
  const char* p = skipWs(json);
  if (*p != '{') return false;
  p = skipWs(p + 1);
  if (*p == '}') return *skipWs(p + 1) == 0;
  for (;;) {
    if (out.n >= MAX_FIELDS) return false;
    Field& f = out.f[out.n];
    p = readString(p, f.key, sizeof f.key);
    if (!p) return false;
    p = skipWs(p);
    if (*p != ':') return false;
    p = skipWs(p + 1);
    if (*p == '"') {
      f.isNumber = false;
      f.num = 0;
      p = readString(p, f.str, sizeof f.str);
      if (!p) return false;
    } else {
      char* end = nullptr;
      double v = strtod(p, &end);
      if (end == p || !isfinite(v)) return false;
      f.isNumber = true;
      f.num = (float)v;
      f.str[0] = 0;
      p = end;
    }
    out.n++;
    p = skipWs(p);
    if (*p == ',') { p = skipWs(p + 1); continue; }
    if (*p == '}') return *skipWs(p + 1) == 0;
    return false;
  }
}

bool setValue(ThcSettings& s, const char* key, float v, const char*& err) {
  const Range* r = nullptr;
  for (const Range& x : kRanges)
    if (strcmp(x.key, key) == 0) r = &x;
  if (!r) { err = tx(Txt::E_UNKNOWN_KEY); return false; }
  if (!(v >= r->lo && v <= r->hi)) { err = tx(Txt::E_RANGE); return false; }
  if      (!strcmp(key, "targetVolts"))   s.targetVolts = v;
  else if (!strcmp(key, "deadbandVolts")) s.deadbandVolts = v;
  else if (!strcmp(key, "gain"))          s.gain = v;
  else if (!strcmp(key, "maxSpeed"))      s.maxSpeed = v;
  else if (!strcmp(key, "pierceDelayMs")) s.pierceDelayMs = (uint32_t)lroundf(v);
  else if (!strcmp(key, "maxOffsetMm"))   s.maxOffsetMm = v;
  else if (!strcmp(key, "maxDownMm"))     s.maxDownMm = v;
  else if (!strcmp(key, "antiDiveDvDt"))  s.antiDiveDvDt = v;
  else if (!strcmp(key, "cornerPct"))     s.cornerPct = v;
  return true;
}

bool applySet(ThcSettings& s, const Message& m, const char*& err) {
  ThcSettings copy = s;
  int values = 0;
  for (int i = 0; i < m.n; i++) {
    const Field& f = m.f[i];
    if (!strcmp(f.key, "cmd") || !strcmp(f.key, "id")) continue;
    if (!strcmp(f.key, "lang")) {
      Lang l;
      if (f.isNumber || !Texts::parseLang(f.str, l)) { err = tx(Txt::E_BAD_LANG); return false; }
      copy.lang = (uint8_t)l;
      values++;
      continue;
    }
    if (!f.isNumber) { err = tx(Txt::E_NOT_NUMBER); return false; }
    if (!setValue(copy, f.key, f.num, err)) return false;
    values++;
  }
  if (!values) { err = tx(Txt::E_NO_VALUES); return false; }
  copy.clampAll();
  s = copy;
  return true;
}

int formatStatus(char* buf, size_t n, const Status& st) {
  return snprintf(buf, n,
                  "{\"type\":\"status\",\"state\":\"%s\",\"code\":%u,\"hold\":\"%s\","
                  "\"volts\":%.1f,\"target\":%.1f,\"offset\":%.2f,\"en\":%d,\"arc\":%d,"
                  "\"adc\":%d,\"mux\":%d,\"lost\":%.2f,\"dvdt\":%.0f,\"vxy\":%.1f,"
                  "\"rssi\":%d,\"up\":%lu}",
                  st.state, (unsigned)st.code, st.hold, st.volts, st.target, st.offset,
                  st.en ? 1 : 0, st.arc ? 1 : 0, st.adc ? 1 : 0, st.mux ? 1 : 0,
                  st.lost, st.dvdt, st.vxy, st.rssi, (unsigned long)st.uptimeMs);
}

int formatSettings(char* buf, size_t n, long id, const ThcSettings& s, const char* err) {
  if (err) {
    return snprintf(buf, n, "{\"type\":\"settings\",\"id\":%ld,\"ok\":0,\"error\":\"%s\"}", id, err);
  }
  return snprintf(buf, n,
                  "{\"type\":\"settings\",\"id\":%ld,\"ok\":1,\"targetVolts\":%.1f,"
                  "\"deadbandVolts\":%.2f,\"gain\":%.2f,\"maxSpeed\":%.1f,\"pierceDelayMs\":%lu,"
                  "\"maxOffsetMm\":%.1f,\"maxDownMm\":%.1f,\"antiDiveDvDt\":%.0f,\"cornerPct\":%.0f,"
                  "\"stepsPerMm\":%.1f,\"voltScale\":%.2f,\"lang\":\"%s\"}",
                  id, s.targetVolts, s.deadbandVolts, s.gain, s.maxSpeed,
                  (unsigned long)s.pierceDelayMs, s.maxOffsetMm, s.maxDownMm, s.antiDiveDvDt,
                  s.cornerPct, s.stepsPerMm, s.voltScale, Texts::code((Lang)s.lang));
}

}  // namespace Remote
