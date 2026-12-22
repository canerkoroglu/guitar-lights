/*
 * ModeButton.h — Phase 8 mode button: a push button between the pin and GND
 * (internal pull-up, no other parts).
 *
 *   short press      next favorite preset, or next preset of all if there are
 *                    no favorites, wrapping around (turns the LEDs on if off)
 *   hold for 0.8 s   LEDs on/off, as soon as the press gets there
 *   keep on to 3 s   Wi-Fi on/off instead: the LEDs go back to how they were
 *
 * Polled from loop() with a 30 ms debounce. Changes go through the same
 * settings merge and deferred save as the web page.
 */
#pragma once
#include <Arduino.h>

#if CONFIG_IDF_TARGET_ESP32S3
#define MODE_BUTTON_PIN_LABEL "D1 / GPIO2"
#else
#define MODE_BUTTON_PIN_LABEL "GPIO25"
#endif

namespace ModeButton {
  void begin();
  void loop();
  // Diagnostic without a button: pressed = internal pull-down instead of
  // the pull-up, so the pin reads LOW like a pressed button.
  void simulate(bool pressed);
}
