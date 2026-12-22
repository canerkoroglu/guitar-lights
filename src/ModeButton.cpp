#include "ModeButton.h"
#include "Config.h"
#include "Presets.h"
#include "WifiAp.h"

namespace {

#if CONFIG_IDF_TARGET_ESP32S3
constexpr uint8_t PIN = 2;    // XIAO D1
#else
constexpr uint8_t PIN = 25;   // DevKit GPIO25
#endif
constexpr uint32_t DEBOUNCE_MS = 30;
constexpr uint32_t LONG_MS     = 800;
constexpr uint32_t WIFI_MS     = 3000;

bool     raw = false, stable = false, longDone = false, wifiDone = false;
uint32_t changedAt = 0, pressedAt = 0;

void setPower(bool on) {
  String err;
  ConfigStore::fromJson(on ? "{\"power\":true}" : "{\"power\":false}", err);
  ConfigStore::requestSave();
  Serial.printf("button: LEDs %s\n", on ? "on" : "off");
}

void shortPress() {
  if (!ConfigStore::snapshot().power) { setPower(true); return; }
  const int id = Presets::next();
  if (Presets::apply(id)) Serial.printf("button: preset %d %s\n", id, Presets::name(id).c_str());
}

}  // namespace

void ModeButton::begin() {
  pinMode(PIN, INPUT_PULLUP);
}

void ModeButton::loop() {
  const uint32_t now = millis();
  const bool     r   = digitalRead(PIN) == LOW;
  if (r != raw) { raw = r; changedAt = now; }

  if (raw != stable && now - changedAt >= DEBOUNCE_MS) {
    stable = raw;
    if (stable) { pressedAt = now; longDone = wifiDone = false; }
    else if (!longDone) shortPress();
  }
  if (stable && !longDone && now - pressedAt >= LONG_MS) {
    longDone = true;
    setPower(!ConfigStore::snapshot().power);
  }
  if (stable && !wifiDone && now - pressedAt >= WIFI_MS) {
    wifiDone = true;
    setPower(!ConfigStore::snapshot().power);   // undo the 0.8 s action
    WifiAp::setOn(!WifiAp::isOn());
  }
}

void ModeButton::simulate(bool pressed) {
  pinMode(PIN, pressed ? INPUT_PULLDOWN : INPUT_PULLUP);
}
