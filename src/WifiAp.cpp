#include "WifiAp.h"
#include <WiFi.h>
#include <Preferences.h>
#include "Config.h"

namespace {

constexpr uint32_t RESTART_DELAY_MS = 1500;   // lets the HTTP reply go out first
constexpr const char* NVS_SPACE = "guitarwifi";
constexpr const char* NVS_KEY   = "pass";

String   password;
bool     restartPending = false;
uint32_t restartAt      = 0;

// WPA2 passphrase: 8-63 printable ASCII characters.
bool valid(const String& p) {
  if (p.length() < 8 || p.length() > 63) return false;
  for (size_t i = 0; i < p.length(); i++) {
    if (p[i] < 0x20 || p[i] > 0x7e) return false;
  }
  return true;
}

void scheduleRestart() {
  restartPending = true;
  restartAt      = millis();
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
  WiFi.mode(WIFI_AP);
  WiFi.softAP(SSID, password.c_str());
}

bool WifiAp::usingDefault() { return password == DEFAULT_PASS; }

bool WifiAp::setPassword(const String& pass) {
  if (!valid(pass)) return false;
  Preferences prefs;
  if (!prefs.begin(NVS_SPACE, false)) return false;
  const bool saved = prefs.putString(NVS_KEY, pass) == pass.length();
  prefs.end();
  if (saved) scheduleRestart();
  return saved;
}

bool WifiAp::resetPassword() { return setPassword(DEFAULT_PASS); }

void WifiAp::loop() {
  if (!restartPending || millis() - restartAt < RESTART_DELAY_MS) return;
  ConfigStore::save();   // a settings change may still be waiting for its deferred save
  ESP.restart();
}
