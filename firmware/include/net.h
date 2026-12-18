// ============================================================
// net.h — WLAN, mDNS (thc-plasma.local) und WebSocket für Kerf
//
// Läuft als eigener Task auf Core 0 (dort sitzt auch der WLAN-Stack); die
// Regelschleife läuft auf Core 1. Der THC regelt ohne WLAN genauso wie vorher.
//
// Zugangsdaten liegen im NVS (Namensraum "wifi"). Einrichten über die serielle
// Konsole (115200 Baud):
//   wifi <Name> <Passwort>        bzw.  wifi "Name mit Leerzeichen" <Passwort>
//   wifi aus                      Zugangsdaten löschen, WLAN aus
//   wifi                          Zustand anzeigen
// Neue Zugangsdaten gelten nach einem Neustart; der THC startet nur neu, wenn er aus ist.
// ============================================================
#pragma once
#include <Arduino.h>

namespace Net {

constexpr const char* HOSTNAME = "thc-plasma";
constexpr uint16_t WS_PORT = 81;
constexpr uint32_t STATUS_PERIOD_MS = 100;

void begin();                         // in setup(); ohne Zugangsdaten bleibt WLAN aus
void service();                       // aus loop() (Core 1): Einstellungen übernehmen
void serialCommand(const char* line); // Zeile von der seriellen Konsole

}  // namespace Net
