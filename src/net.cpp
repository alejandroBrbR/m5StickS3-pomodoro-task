#include "net.h"

#include <DNSServer.h>
#include <Preferences.h>
#include <WiFi.h>

#include "clock.h"
#include "config.h"
#include "storage.h"
#include "web.h"

namespace net {

enum Mode { OFF, STA, SETUP };
static Mode mode = OFF;
static bool ready = false;  // connected and services started
static char ssid[33], pass[65], ap[20];
static DNSServer dns;
static uint32_t switchAt = 0;  // pending switch from setup to the new network

void begin() {
  Preferences p;
  if (p.begin("wifi", false)) {  // read-write so a missing namespace is created, not logged as an error
    if (p.isKey("ssid")) {
      p.getString("ssid", ssid, sizeof(ssid));
      p.getString("pass", pass, sizeof(pass));
    }
    p.end();
  }
  if (!ssid[0]) {
    snprintf(ssid, sizeof(ssid), "%s", WIFI_SSID);
    snprintf(pass, sizeof(pass), "%s", WIFI_PASS);
  }
  uint64_t mac = ESP.getEfuseMac();
  snprintf(ap, sizeof(ap), "Pomodoro-%02X%02X", (unsigned)((mac >> 32) & 0xFF), (unsigned)((mac >> 40) & 0xFF));
}

bool setupActive() { return mode == SETUP; }
const char* apName() { return ap; }
bool hasNetwork() { return ssid[0] != 0; }
bool connected() { return mode == STA && WiFi.status() == WL_CONNECTED; }

static void stop() {
  if (mode == SETUP) {
    dns.stop();
    WiFi.softAPdisconnect(true);
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  mode = OFF;
  ready = false;
}

static void startSta() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(MDNS_NAME);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, pass);
  mode = STA;
  ready = false;
}

static void startSetup() {
  stop();
  WiFi.mode(WIFI_AP_STA);  // STA side is used to scan for networks
  WiFi.softAP(ap);
  dns.start(53, "*", WiFi.softAPIP());  // every name resolves to us: captive portal
  WiFi.scanNetworks(true);
  web::begin();
  mode = SETUP;
  switchAt = 0;
  Serial.printf("WiFi setup: join \"%s\", open http://%s\n", ap, WiFi.softAPIP().toString().c_str());
}

void toggleSetup() {
  if (mode == SETUP) stop();  // loop() reconnects to the saved network
  else startSetup();
}

void saveNetwork(const char* s, const char* p) {
  snprintf(ssid, sizeof(ssid), "%s", s);
  snprintf(pass, sizeof(pass), "%s", p);
  Preferences prefs;
  prefs.begin("wifi", false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.end();
  store::settings.wifiOn = 1;
  store::saveSettings();
  switchAt = millis() + 1500;  // let the confirmation page reach the phone first
}

void loop(bool wifiOn) {
  if (mode == SETUP) {
    dns.processNextRequest();
    if (switchAt && millis() >= switchAt) stop();
    return;
  }
  bool want = wifiOn && hasNetwork();
  if (want && mode == OFF) startSta();
  if (!want && mode == STA) stop();
  if (mode == STA && !ready && WiFi.status() == WL_CONNECTED) {
    ready = true;
    clockx::startNtp();
    web::begin();
    Serial.printf("WiFi OK: http://%s  (http://%s.local)\n", WiFi.localIP().toString().c_str(), MDNS_NAME);
  }
}

}  // namespace net
