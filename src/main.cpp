// JMS CNC Battery Unlock: Copyright (C) 2026 Rev. J. Money (jmscnc.com)
// SPDX-License-Identifier: GPL-3.0-or-later
// JMS CNC Battery Unlock, for Makita 18V LXT packs (jmscnc.com). GPL-3.0.
// The ESP32 serves an open Wi-Fi hotspot with a control page; joining the hotspot pops the page
// up (captive portal). The ESP32 re-reads and re-checks the pack
// itself before every unlock, so nothing sent from a browser can skip the safety rules.

#include <Arduino.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>

#include "config.h"
#include "lxt.h"
#include "makita_bus.h"
#include "page.h"

namespace {

const IPAddress AP_IP(192, 168, 4, 1);
DNSServer dns;
WebServer server(80);

String hex(const uint8_t* d, int n) {
  String s;
  char b[4];
  for (int i = 0; i < n; i++) {
    snprintf(b, sizeof b, "%02X", d[i]);
    if (i) s += ' ';
    s += b;
  }
  return s;
}

String jsonStr(const std::string& s) {
  String o = "\"";
  for (char c : s) {
    if (c == '"' || c == '\\') o += '\\';
    o += c;
  }
  return o + "\"";
}

String packJson(const PackInfo& p, const Verdict& v, const String& resultJson) {
  String j = "{";
  j += "\"present\":" + String(p.present ? "true" : "false");
  j += ",\"ok\":" + String(v.ok ? "true" : "false");
  j += ",\"reasons\":[";
  for (size_t i = 0; i < v.reasons.size(); i++) j += (i ? "," : "") + jsonStr(v.reasons[i]);
  j += "]";
  if (p.present) {
    char b[24], st[4];
    j += ",\"model\":" + jsonStr(p.model);
    j += ",\"f0513\":" + String(p.f0513 ? "true" : "false");
    j += ",\"locked\":" + String(p.locked ? "true" : "false");
    snprintf(st, sizeof st, "%02X", p.statusCode);
    j += ",\"status_code\":\"" + String(st) + "\"";
    j += ",\"charge_count\":" + String(p.chargeCount);
    j += ",\"capacity_ah\":" + String(p.capacityAh, 1);
    snprintf(b, sizeof b, "%04d-%02d-%02d", p.mfgYear, p.mfgMonth, p.mfgDay);
    j += ",\"mfg\":\"" + String(b) + "\"";
    j += ",\"rom\":\"" + hex(p.rom, 8) + "\"";
    j += ",\"msg\":\"" + hex(p.msg, 32) + "\"";
    j += ",\"have_cells\":" + String(p.haveCells ? "true" : "false");
    j += ",\"pack_mv\":" + String(p.packMv);
    j += ",\"cells_mv\":[";
    for (int i = 0; i < 5; i++) j += (i ? "," : "") + String(p.cellMv[i]);
    j += "]";
    j += ",\"temp1\":" + String(p.temp1, 1);
    j += ",\"temp2\":" + (p.haveTemp2 ? String(p.temp2, 1) : String("null"));
  }
  if (resultJson.length()) j += ",\"result\":" + resultJson;
  return j + "}";
}

void logPack(const char* tag, const PackInfo& p, const Verdict& v) {
  Serial.printf("[%s] present=%d model=%s locked=%d status=%02X cells=%d,%d,%d,%d,%d pack=%d t1=%.1f ok=%d\n",
                tag, p.present, p.model.c_str(), p.locked, p.statusCode, p.cellMv[0], p.cellMv[1],
                p.cellMv[2], p.cellMv[3], p.cellMv[4], p.packMv, p.temp1, v.ok);
  Serial.printf("  rom: %s\n  msg: %s\n", hex(p.rom, 8).c_str(), hex(p.msg, 32).c_str());
  for (auto& r : v.reasons) Serial.printf("  refuse: %s\n", r.c_str());
}

void sendJson(const String& body) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", body);
}

void handleRead() {
  PackInfo p = lxt::read();
  Verdict v = checkUnlock(p);
  logPack("read", p, v);
  sendJson(packJson(p, v, ""));
}

void handleUnlock() {
  // Never trust the page: read the pack fresh and re-run every check right here.
  PackInfo p = lxt::read();
  Verdict v = checkUnlock(p);
  logPack("unlock-check", p, v);
  if (!v.ok) {
    sendJson(packJson(p, v, ""));
    return;
  }
  lxt::clearErrors();
  delay(500);
  PackInfo after = lxt::read();
  Verdict va = checkUnlock(after);
  logPack("after-unlock", after, va);
  String result = after.present && !after.locked
      ? "{\"unlocked\":true,\"text\":\"Lock cleared. First charge: Makita charger, outdoors or on a non-flammable surface, and stay with it.\"}"
      : "{\"unlocked\":false,\"text\":\"The pack still reports LOCKED. This pack may not accept the clear command.\"}";
  sendJson(packJson(after, va, result));
}

void handleRoot() { server.send_P(200, "text/html", PAGE_HTML); }

void handleNotFound() {
  // Phones probe random URLs to detect a captive portal; send them all to the control page.
  server.sendHeader("Location", "http://192.168.4.1/", true);
  server.send(302, "text/plain", "");
}

}  // namespace

void setup() {
  Serial.begin(115200);
  bus::begin(PIN_DATA, PIN_ENABLE);

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
  WiFi.softAP(AP_SSID);  // no password: open hotspot
  dns.start(53, "*", AP_IP);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/read", HTTP_GET, handleRead);
  server.on("/api/unlock", HTTP_POST, handleUnlock);
  server.onNotFound(handleNotFound);
  server.begin();

  Serial.printf("JMS CNC Battery Unlock ready. Join Wi-Fi \"%s\", page at http://192.168.4.1/\n", AP_SSID);
}

void loop() {
  dns.processNextRequest();
  server.handleClient();
}
