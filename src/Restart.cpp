#include "Restart.h"
#include <Arduino.h>
#include "Config.h"

static constexpr uint32_t DELAY_MS = 1500;
static bool     pending     = false;
static uint32_t scheduledAt = 0;

void Restart::schedule() {
  pending     = true;
  scheduledAt = millis();
}

void Restart::loop() {
  if (!pending || millis() - scheduledAt < DELAY_MS) return;
  ConfigStore::save();   // a change may still be waiting for its deferred save
  ESP.restart();
}
