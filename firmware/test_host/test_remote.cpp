// ============================================================
// PC-Test des Fernzugriff-Protokolls (src/remote.cpp), ohne Gerät.
// Bauen + starten: siehe run_tests.sh
// ============================================================
#include <Arduino.h>
#include <cstdio>
#include <cstring>
#include "remote.h"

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
#define CHECK(cond, ...) do { checks++; if (!(cond)) { failures++; printf("  FEHLER: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main() {
  using namespace Remote;
  Message m;

  CHECK(parse("{\"cmd\":\"set\",\"id\":8,\"targetVolts\":128.5}", m), "flaches Objekt lesen");
  CHECK(m.n == 3 && m.get("targetVolts") && m.get("targetVolts")->num == 128.5f, "Zahl gelesen");
  CHECK(m.get("cmd") && !m.get("cmd")->isNumber && !strcmp(m.get("cmd")->str, "set"), "String gelesen");
  CHECK(parse(" { } ", m) && m.n == 0, "leeres Objekt");
  CHECK(!parse("{\"a\":{\"b\":1}}", m), "Verschachtelung abgelehnt");
  CHECK(!parse("{\"a\":1,}", m), "Komma am Ende abgelehnt");
  CHECK(!parse("{\"a\":1} x", m), "Rest nach dem Objekt abgelehnt");
  CHECK(!parse("{\"a\":nan}", m), "nan abgelehnt");
  CHECK(!parse("{\"a\\\"\":1}", m), "Escapes abgelehnt");
  CHECK(!parse("[1,2]", m), "Array abgelehnt");

  ThcSettings s;
  const char* err = nullptr;
  parse("{\"cmd\":\"set\",\"id\":1,\"targetVolts\":131,\"pierceDelayMs\":650.4}", m);
  CHECK(applySet(s, m, err), "gültige Werte übernommen");
  CHECK(s.targetVolts == 131.0f && s.pierceDelayMs == 650, "Werte gesetzt (%f, %u)", s.targetVolts, (unsigned)s.pierceDelayMs);

  ThcSettings before = s;
  parse("{\"cmd\":\"set\",\"id\":2,\"targetVolts\":140,\"gain\":9}", m);
  CHECK(!applySet(s, m, err), "Wert außerhalb abgelehnt");
  CHECK(s.targetVolts == before.targetVolts, "bei Fehler nichts übernommen (alles oder nichts)");

  parse("{\"cmd\":\"set\",\"stepsPerMm\":800}", m);
  CHECK(!applySet(s, m, err), "Kalibrierung über das Netz gesperrt");
  parse("{\"cmd\":\"set\",\"targetVolts\":\"130\"}", m);
  CHECK(!applySet(s, m, err), "Text statt Zahl abgelehnt");
  parse("{\"cmd\":\"set\",\"id\":3}", m);
  CHECK(!applySet(s, m, err), "set ohne Werte abgelehnt");

  char buf[400];
  Status st{"AKTIV", 3, "", 118.44f, 120.0f, 0.42f, 0.0f, 3.0f, 41.2f, true, true, true, false, -58, 123456};
  int n = formatStatus(buf, sizeof buf, st);
  CHECK(n > 0 && n < (int)sizeof buf, "Status passt in den Puffer (%d)", n);
  CHECK(parse(buf, m), "Status ist selbst lesbares flaches JSON: %s", buf);
  CHECK(m.get("volts") && m.get("volts")->num == 118.4f && m.get("en")->num == 1, "Statuswerte");

  n = formatSettings(buf, sizeof buf, 8, s, nullptr);
  CHECK(n > 0 && n < (int)sizeof buf && parse(buf, m) && m.get("targetVolts")->num == 131.0f, "Einstellungen lesbar: %s", buf);
  n = formatSettings(buf, sizeof buf, 9, s, "THC ist nicht aus");
  CHECK(parse(buf, m) && m.get("ok")->num == 0 && !strcmp(m.get("error")->str, "THC ist nicht aus"), "Fehlerantwort");

  printf("Fernzugriff: %d Prüfungen, %d Fehler\n", checks, failures);
  return failures ? 1 : 0;
}
