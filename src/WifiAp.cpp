#include "WifiAp.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include "Config.h"
#include "IdleTimer.h"
#include "Restart.h"

namespace {

constexpr const char* NVS_SPACE = "guitarwifi";
constexpr const char* NVS_KEY   = "pass";

String    password;
bool      on = false;
IdleTimer unused;

// WPA2 passphrase: 8-63 printable ASCII characters.
bool valid(const String& p) {
  if (p.length() < 8 || p.length() > 63) return false;
  for (size_t i = 0; i < p.length(); i++) {
    if (p[i] < 0x20 || p[i] > 0x7e) return false;
  }
  return true;
}

void start() {
  WiFi.mode(WIFI_AP);
  on = WiFi.softAP(WifiAp::SSID, password.c_str());
  if (on && MDNS.begin(WifiAp::MDNS_NAME)) MDNS.addService("http", "tcp", 80);
  unused.restart();
}

}  // namespace

void WifiAp::begin() {
  Preferences prefs;
  // Read-write, so the namespace is created on the first boot.
  if (prefs.begin(NVS_SPACE, false)) {
    password = prefs.getString(NVS_KEY, DEFAULT_PASS);
    prefs.end();
  }
  if (!valid(password)) password = DEFAULT_PASS;
  start();
}

bool WifiAp::isOn() { return on; }

void WifiAp::setOn(bool wanted) {
  if (wanted == on) return;
  if (wanted) {
    start();
  } else {
    MDNS.end();
    WiFi.mode(WIFI_OFF);
    on = false;
  }
  Serial.printf("wifi: %s\n", on ? "on" : "off");
}

void WifiAp::loop() {
  if (!on) return;
  // Once a second: asking the driver for its client list is not free.
  static uint32_t lastCheck = 0;
  const uint32_t now = millis();
  if (now - lastCheck < 1000) return;
  lastCheck = now;
  const uint32_t timeout = ConfigStore::snapshot().wifiOffMin * 60000UL;
  if (unused.update(now, WiFi.softAPgetStationNum() > 0, timeout)) setOn(false);
}

bool WifiAp::usingDefault() { return password == DEFAULT_PASS; }

bool WifiAp::setPassword(const String& pass) {
  if (!valid(pass)) return false;
  Preferences prefs;
  if (!prefs.begin(NVS_SPACE, false)) return false;
  const bool saved = prefs.putString(NVS_KEY, pass) == pass.length();
  prefs.end();
  if (saved) Restart::schedule();
  return saved;
}

bool WifiAp::resetPassword() { return setPassword(DEFAULT_PASS); }
