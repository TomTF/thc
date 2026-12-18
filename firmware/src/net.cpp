// ============================================================
// net.cpp — WLAN, mDNS und WebSocket-Schnittstelle (siehe net.h, remote.h)
//
// Aufteilung:
//  - Net-Task (Core 0): WLAN halten, WebSocket bedienen, Status 10x/s senden.
//    Liest Messwerte nur (32-Bit-Werte, auf dem ESP32 atomar).
//  - service() in loop() (Core 1): nimmt get/set-Anfragen aus einer Queue,
//    prüft Zustand und Menü, übernimmt Einstellungen und beantwortet sie.
//    So schreibt nur Core 1 in gSettings, wie bisher Menü und Drehknopf.
// ============================================================
#include "net.h"
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebSocketsServer.h>
#include <WiFi.h>
#include "arc_sensor.h"
#include "remote.h"
#include "thc_controller.h"
#include "thc_settings.h"
#include "ui.h"

namespace Net {

namespace {

constexpr size_t MSG_LEN = 256;
constexpr size_t REPLY_LEN = 400;

struct Request {
  uint8_t client;
  char text[MSG_LEN];
};
struct Reply {
  uint8_t client;
  char text[REPLY_LEN];
};

WebSocketsServer sWs(WS_PORT);
QueueHandle_t sRequests = nullptr;
QueueHandle_t sReplies = nullptr;
char sSsid[33] = {0};
char sPass[65] = {0};
volatile bool sOnline = false;

const char* holdName(HoldReason r) {
  switch (r) {
    case HoldReason::ENABLE_OFF: return "EN";
    case HoldReason::DIVE:       return "DIVE";
    case HoldReason::CORNER:     return "ECKE";
    case HoldReason::VOLTAGE:    return "SPG";
    case HoldReason::ADC:        return "ADC";
    default:                     return "";
  }
}

void onEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  if (type != WStype_TEXT) return;
  Request r;
  r.client = num;
  if (length >= sizeof r.text) {
    Reply e{num, {0}};
    Remote::formatSettings(e.text, sizeof e.text, -1, gSettings, "Nachricht zu lang");
    sWs.sendTXT(num, e.text);
    return;
  }
  memcpy(r.text, payload, length);
  r.text[length] = 0;
  // Volle Queue: eine Anfrage ist noch offen; der Client soll warten.
  if (xQueueSend(sRequests, &r, 0) != pdTRUE) {
    Reply e{num, {0}};
    Remote::formatSettings(e.text, sizeof e.text, -1, gSettings, "THC beschäftigt, bitte gleich nochmal");
    sWs.sendTXT(num, e.text);
  }
}

void sendStatus() {
  Remote::Status st;
  st.state = ThcController::stateName();
  st.code = (uint8_t)ThcController::state();
  st.hold = holdName(ThcController::holdReason());
  st.volts = ArcSensor::volts();
  st.target = gSettings.targetVolts;
  st.offset = ThcController::offsetMm();
  st.lost = ThcController::lostMm();
  st.dvdt = ArcSensor::dvdt();
  st.vxy = ThcController::xySpeed();
  st.en = ThcController::enableInput();
  st.arc = ThcController::arcOkInput();
  st.adc = ArcSensor::healthy();
  st.mux = ThcController::muxFault();
  st.rssi = WiFi.RSSI();
  st.uptimeMs = millis();
  char buf[REPLY_LEN];
  int n = Remote::formatStatus(buf, sizeof buf, st);
  if (n > 0 && n < (int)sizeof buf) sWs.broadcastTXT(buf, n);
}

void netTask(void*) {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.setAutoReconnect(true);
  WiFi.begin(sSsid, sPass);
  sWs.begin();
  sWs.onEvent(onEvent);
  bool mdns = false;
  uint32_t lastStatus = 0;
  for (;;) {
    bool online = WiFi.status() == WL_CONNECTED;
    if (online && !sOnline) {
      Serial.printf("WLAN verbunden: %s (%s), ws://%s.local:%u/\n", WiFi.localIP().toString().c_str(), sSsid, HOSTNAME, WS_PORT);
      if (!mdns && MDNS.begin(HOSTNAME)) {
        MDNS.addService("ws", "tcp", WS_PORT);
        mdns = true;
      }
    }
    sOnline = online;
    sWs.loop();
    Reply rep;
    while (xQueueReceive(sReplies, &rep, 0) == pdTRUE) sWs.sendTXT(rep.client, rep.text);
    if (online && millis() - lastStatus >= STATUS_PERIOD_MS) {
      lastStatus = millis();
      sendStatus();
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void loadCredentials() {
  Preferences p;
  p.begin("wifi", true);
  p.getString("ssid", sSsid, sizeof sSsid);
  p.getString("pass", sPass, sizeof sPass);
  p.end();
}

}  // namespace

void begin() {
  loadCredentials();
  if (!sSsid[0]) {
    Serial.println(F("WLAN aus (keine Zugangsdaten). Einrichten: wifi <Name> <Passwort>"));
    return;
  }
  sRequests = xQueueCreate(1, sizeof(Request));
  sReplies = xQueueCreate(2, sizeof(Reply));
  // Core 0 wie der WLAN-Stack, niedrige Priorität: die Regelschleife läuft auf Core 1.
  xTaskCreatePinnedToCore(netTask, "thc_net", 8192, nullptr, 1, nullptr, 0);
}

void service() {
  if (!sRequests) return;
  Request req;
  if (xQueueReceive(sRequests, &req, 0) != pdTRUE) return;
  Reply rep;
  rep.client = req.client;
  Remote::Message m;
  long id = -1;
  const char* err = nullptr;
  if (!Remote::parse(req.text, m)) {
    err = "Nachricht nicht lesbar";
  } else {
    const Remote::Field* cmd = m.get("cmd");
    const Remote::Field* idf = m.get("id");
    if (idf && idf->isNumber) id = (long)idf->num;
    if (!cmd || cmd->isNumber) {
      err = "cmd fehlt";
    } else if (!strcmp(cmd->str, "get")) {
      // nur lesen
    } else if (!strcmp(cmd->str, "set")) {
      if (ThcController::state() != ThcState::PASSTHROUGH) err = "THC ist nicht aus (nur ohne Schnitt einstellbar)";
      else if (Ui::menuOpen()) err = "Menü am THC ist offen";
      else if (Remote::applySet(gSettings, m, err)) Ui::settingsChanged();
    } else {
      err = "unbekannter Befehl";
    }
  }
  Remote::formatSettings(rep.text, sizeof rep.text, id, gSettings, err);
  xQueueSend(sReplies, &rep, pdMS_TO_TICKS(10));
}

void serialCommand(const char* line) {
  if (strncmp(line, "wifi", 4) != 0) return;
  const char* p = line + 4;
  while (*p == ' ') p++;
  if (!*p) {
    Serial.printf("WLAN: %s, Name \"%s\"%s\n", sOnline ? "verbunden" : (sSsid[0] ? "nicht verbunden" : "aus"), sSsid,
                  sOnline ? (String(", ") + WiFi.localIP().toString()).c_str() : "");
    return;
  }
  char ssid[33] = {0}, pass[65] = {0};
  if (!strcmp(p, "aus")) {
    // leere Zugangsdaten
  } else {
    size_t i = 0;
    if (*p == '"') {
      p++;
      while (*p && *p != '"' && i < sizeof ssid - 1) ssid[i++] = *p++;
      if (*p == '"') p++;
    } else {
      while (*p && *p != ' ' && i < sizeof ssid - 1) ssid[i++] = *p++;
    }
    while (*p == ' ') p++;
    strncpy(pass, p, sizeof pass - 1);
    if (!ssid[0]) {
      Serial.println(F("Aufruf: wifi <Name> <Passwort>"));
      return;
    }
  }
  if (ThcController::state() != ThcState::PASSTHROUGH) {
    Serial.println(F("Nur bei THC aus (kein Schnitt)."));
    return;
  }
  Preferences pr;
  pr.begin("wifi", false);
  pr.putString("ssid", ssid);
  pr.putString("pass", pass);
  pr.end();
  Serial.println(ssid[0] ? F("Gespeichert. Neustart …") : F("WLAN-Zugangsdaten gelöscht. Neustart …"));
  delay(200);
  ESP.restart();  // der Pulldown stellt den Mux beim Neustart auf FluidNC
}

}  // namespace Net
