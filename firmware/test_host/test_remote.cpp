// ============================================================
// PC test of the remote access protocol (src/remote.cpp), without the device.
// Build + run: see run_tests.sh
// ============================================================
#include <Arduino.h>
#include <cstdio>
#include <cstring>
#include "remote.h"
#include "texts.h"

SerialMock Serial;
uint32_t millis() { return 0; }
uint32_t micros() { return 0; }
void delayMicroseconds(uint32_t) {}
void pinMode(int, int) {}
void digitalWrite(int, int) {}
int digitalRead(int) { return 0; }
void sim_gpio_set(uint32_t) {}
void sim_gpio_clr(uint32_t) {}

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { checks++; if (!(cond)) { failures++; printf("  FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main() {
  using namespace Remote;
  Message m;
  Texts::setLang(Lang::DE);

  CHECK(parse("{\"cmd\":\"set\",\"id\":8,\"targetVolts\":128.5}", m), "read flat object");
  CHECK(m.n == 3 && m.get("targetVolts") && m.get("targetVolts")->num == 128.5f, "number read");
  CHECK(m.get("cmd") && !m.get("cmd")->isNumber && !strcmp(m.get("cmd")->str, "set"), "string read");
  CHECK(parse(" { } ", m) && m.n == 0, "empty object");
  CHECK(!parse("{\"a\":{\"b\":1}}", m), "nesting rejected");
  CHECK(!parse("{\"a\":1,}", m), "trailing comma rejected");
  CHECK(!parse("{\"a\":1} x", m), "trailing data after the object rejected");
  CHECK(!parse("{\"a\":nan}", m), "nan rejected");
  CHECK(!parse("{\"a\\\"\":1}", m), "escapes rejected");
  CHECK(!parse("[1,2]", m), "array rejected");

  ThcSettings s;
  const char* err = nullptr;
  parse("{\"cmd\":\"set\",\"id\":1,\"targetVolts\":131,\"pierceDelayMs\":650.4}", m);
  CHECK(applySet(s, m, err), "valid values applied");
  CHECK(s.targetVolts == 131.0f && s.pierceDelayMs == 650, "values set (%f, %u)", s.targetVolts, (unsigned)s.pierceDelayMs);

  ThcSettings before = s;
  parse("{\"cmd\":\"set\",\"id\":2,\"targetVolts\":140,\"gain\":9}", m);
  CHECK(!applySet(s, m, err), "out-of-range value rejected");
  CHECK(s.targetVolts == before.targetVolts, "nothing applied on error (all or nothing)");

  parse("{\"cmd\":\"set\",\"stepsPerMm\":800}", m);
  CHECK(!applySet(s, m, err), "calibration locked over the network");
  parse("{\"cmd\":\"set\",\"targetVolts\":\"130\"}", m);
  CHECK(!applySet(s, m, err), "text instead of number rejected");
  parse("{\"cmd\":\"set\",\"id\":3}", m);
  CHECK(!applySet(s, m, err), "set without values rejected");

  char buf[400];
  Status st{"AKTIV", 3, "", 118.44f, 120.0f, 0.42f, 0.0f, 3.0f, 41.2f, true, true, true, false, -58, 123456};
  int n = formatStatus(buf, sizeof buf, st);
  CHECK(n > 0 && n < (int)sizeof buf, "status fits in the buffer (%d)", n);
  CHECK(parse(buf, m), "status is itself readable flat JSON: %s", buf);
  CHECK(m.get("volts") && m.get("volts")->num == 118.4f && m.get("en")->num == 1, "status values");

  n = formatSettings(buf, sizeof buf, 8, s, nullptr);
  CHECK(n > 0 && n < (int)sizeof buf && parse(buf, m) && m.get("targetVolts")->num == 131.0f, "settings readable: %s", buf);
  n = formatSettings(buf, sizeof buf, 9, s, "THC ist nicht aus");
  CHECK(parse(buf, m) && m.get("ok")->num == 0 && !strcmp(m.get("error")->str, "THC ist nicht aus"), "error reply");

  // ---- Language ----
  parse("{\"cmd\":\"set\",\"id\":4,\"gain\":9}", m);
  CHECK(!applySet(s, m, err) && !strcmp(err, "Wert außerhalb des zulässigen Bereichs"), "German error text: %s", err);
  Texts::setLang(Lang::EN);
  CHECK(!applySet(s, m, err) && !strcmp(err, "value outside the allowed range"), "English error text: %s", err);
  parse("{\"cmd\":\"set\",\"stepsPerMm\":800}", m);
  CHECK(!applySet(s, m, err) && !strcmp(err, "unknown or locked setting"), "English error text: %s", err);

  s.lang = (uint8_t)Lang::EN;
  parse("{\"cmd\":\"set\",\"id\":5,\"lang\":\"de\"}", m);
  CHECK(applySet(s, m, err) && s.lang == (uint8_t)Lang::DE, "lang de over the network");
  parse("{\"cmd\":\"set\",\"id\":6,\"lang\":\"EN\",\"targetVolts\":125}", m);
  CHECK(applySet(s, m, err) && s.lang == (uint8_t)Lang::EN && s.targetVolts == 125.0f, "lang en together with a value");
  before = s;
  parse("{\"cmd\":\"set\",\"lang\":\"fr\",\"targetVolts\":126}", m);
  CHECK(!applySet(s, m, err) && !strcmp(err, "unknown language (de or en)") && s.targetVolts == before.targetVolts,
        "unknown language rejected, nothing applied");
  parse("{\"cmd\":\"set\",\"lang\":1}", m);
  CHECK(!applySet(s, m, err), "lang as a number rejected");

  n = formatSettings(buf, sizeof buf, 10, s, nullptr);
  CHECK(n > 0 && n < (int)sizeof buf && parse(buf, m) && m.get("lang") && !strcmp(m.get("lang")->str, "en") &&
        m.get("targetVolts") && m.get("cornerPct") && m.get("voltScale"), "settings reply with lang: %s", buf);
  Texts::setLang(Lang::DE);

  printf("Remote access: %d checks, %d failures\n", checks, failures);
  return failures ? 1 : 0;
}
