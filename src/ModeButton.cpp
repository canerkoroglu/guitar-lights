#include "ModeButton.h"
#include "Config.h"
#include "Presets.h"

namespace {

#if CONFIG_IDF_TARGET_ESP32S3
constexpr uint8_t PIN = 2;    // XIAO D1
#else
constexpr uint8_t PIN = 25;   // DevKit GPIO25
#endif
constexpr uint32_t DEBOUNCE_MS = 30;
constexpr uint32_t LONG_MS     = 800;

bool     raw = false, stable = false, longDone = false;
uint32_t changedAt = 0, pressedAt = 0;

void setPower(bool on) {
  String err;
  ConfigStore::fromJson(on ? "{\"power\":true}" : "{\"power\":false}", err);
  ConfigStore::requestSave();
  Serial.printf("button: LEDs %s\n", on ? "on" : "off");
}

void shortPress() {
  if (!ConfigStore::snapshot().power) { setPower(true); return; }
  const size_t next = (size_t)(Presets::current() + 1) % Presets::count();
  if (Presets::apply(next)) Serial.printf("button: preset %u %s\n", (unsigned)next, Presets::name(next));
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
    if (stable) { pressedAt = now; longDone = false; }
    else if (!longDone) shortPress();
  }
  if (stable && !longDone && now - pressedAt >= LONG_MS) {
    longDone = true;
    setPower(!ConfigStore::snapshot().power);
  }
}

void ModeButton::simulate(bool pressed) {
  pinMode(PIN, pressed ? INPUT_PULLDOWN : INPUT_PULLUP);
}
