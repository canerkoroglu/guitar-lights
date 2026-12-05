#include "StatusLed.h"
#include <Arduino.h>
#include <WiFi.h>

#if defined(ARDUINO_XIAO_ESP32S3)

namespace {

constexpr uint8_t  PIN              = LED_BUILTIN;   // GPIO21, LED to 3V3: LOW = on
constexpr uint32_t BOOT_TOGGLE_MS   = 500;
constexpr uint32_t CLIENT_PERIOD_MS = 10000;
constexpr uint32_t CLIENT_FLASH_MS  = 200;
constexpr uint32_t TICK_MS          = 50;
constexpr uint32_t POLL_MS          = 250;           // how often to ask Wi-Fi for clients

volatile bool ready = false;

void write(bool on) { digitalWrite(PIN, on ? LOW : HIGH); }

void ledTask(void*) {
  const uint32_t bootStart = millis();
  uint32_t lastPoll = 0, connectedSince = 0;
  bool connected = false;

  for (;;) {
    const uint32_t now = millis();
    bool on;
    if (!ready) {
      on = ((now - bootStart) / BOOT_TOGGLE_MS) % 2 == 0;
    } else {
      if (now - lastPoll >= POLL_MS) {
        lastPoll = now;
        const bool c = WiFi.softAPgetStationNum() > 0;
        if (c && !connected) connectedSince = now;   // flash right away on join
        connected = c;
      }
      on = connected ? (now - connectedSince) % CLIENT_PERIOD_MS < CLIENT_FLASH_MS : true;
    }
    write(on);
    vTaskDelay(pdMS_TO_TICKS(TICK_MS));
  }
}

}  // namespace

void StatusLed::begin() {
  pinMode(PIN, OUTPUT);
  write(true);
  xTaskCreatePinnedToCore(ledTask, "statusLed", 3072, nullptr, 1, nullptr, 0);
}

void StatusLed::setReady() { ready = true; }

#else

void StatusLed::begin() {}
void StatusLed::setReady() {}

#endif
