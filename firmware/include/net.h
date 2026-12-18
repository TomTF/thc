// ============================================================
// net.h — WiFi, mDNS (thc-plasma.local) and WebSocket for Kerf
//
// Runs as its own task on core 0 (where the WiFi stack lives too); the
// control loop runs on core 1. The THC controls without WiFi just as before.
//
// Credentials are stored in NVS (namespace "wifi"). Set them up via the serial
// console (115200 baud, commands in console.h):
//   wifi <name> <password>        or  wifi "name with spaces" <password>
//   wifi off (or: wifi aus)       delete credentials, WiFi off
//   wifi                          show status
// New credentials take effect after a restart; the THC only restarts when it is off.
// ============================================================
#pragma once
#include <Arduino.h>

namespace Net {

constexpr const char* HOSTNAME = "thc-plasma";
constexpr uint16_t WS_PORT = 81;
constexpr uint32_t STATUS_PERIOD_MS = 100;

void begin();                         // in setup(); without credentials WiFi stays off
void service();                       // from loop() (core 1): apply settings
void printStatus();                   // serial: "wifi"
// serial: store credentials (empty ssid = delete) and restart; refused unless the THC is off
void storeCredentials(const char* ssid, const char* pass);

}  // namespace Net
