/*
 * WifiAp.h — the board's own Wi-Fi access point, its password, and switching
 * it off to save power.
 *
 * Password: DEFAULT_PASS until it is changed on the web page (POST /api/wifi)
 * or over USB serial. It is kept in its own NVS namespace, apart from
 * Settings, so GET /api/config and "Reset settings" never touch it. A change
 * is saved at once and takes effect by restarting the board (Restart.h). A
 * forgotten password is recovered over USB: serial command "wifi reset".
 *
 * On/off: the access point is always on after a restart. It goes off after
 * Settings::wifiOffMin minutes without a connected device (0 = never), or by
 * holding the mode button for 3 s, which also switches it back on. Off is
 * never saved, so a power cycle always brings the web page back.
 */
#pragma once
#include <Arduino.h>

namespace WifiAp {
  constexpr const char* SSID         = "GuitarRGB";
  constexpr const char* DEFAULT_PASS = "guitarled";
  constexpr const char* MDNS_NAME    = "guitar";   // http://guitar.local/

  void   begin();                          // load the password and start the AP
  void   loop();                           // call from loop(): automatic switch-off
  bool   isOn();
  void   setOn(bool on);
  bool   usingDefault();                   // still the published default password?
  bool   setPassword(const String& pass);  // false = not valid or not saved; true = saved, restarting
  bool   resetPassword();                  // back to DEFAULT_PASS; true = saved, restarting
}
