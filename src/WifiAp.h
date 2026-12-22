/*
 * WifiAp.h — the board's own Wi-Fi access point and its password.
 *
 * The password is DEFAULT_PASS until it is changed on the web page
 * (POST /api/wifi) or over USB serial. It is kept in its own NVS namespace,
 * apart from Settings, so GET /api/config and "Reset defaults" never touch it.
 * A forgotten password is recovered over USB: serial command "wifi reset".
 *
 * A change is saved at once and takes effect by restarting the board shortly
 * after, so the reply still reaches the page and every device reconnects.
 */
#pragma once
#include <Arduino.h>

namespace WifiAp {
  constexpr const char* SSID         = "GuitarRGB";
  constexpr const char* DEFAULT_PASS = "guitarled";

  void   begin();                          // load the password and start the AP
  bool   usingDefault();                   // still the published default password?
  bool   setPassword(const String& pass);  // false = not valid or not saved; true = saved, restarting
  bool   resetPassword();                  // back to DEFAULT_PASS; true = saved, restarting
  void   loop();                           // call from loop(): runs the pending restart
}
