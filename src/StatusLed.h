/*
 * StatusLed.h — the XIAO ESP32S3's onboard user LED (GPIO21, single color)
 * shows the system state:
 *
 *   booting                 blinks, 0.5 s on / 0.5 s off
 *   ready, nobody on Wi-Fi  steady on
 *   a client on the AP      off, with a short flash every 10 s
 *                           (the first flash right when the client joins)
 *
 * "Ready" means setup() finished and the guitar input started. If the
 * guitar input fails to start, the LED keeps the boot blink.
 *
 * A small task on core 0 drives the LED, so it also blinks while setup()
 * is blocked. On boards without this LED (the ESP32 DevKit build) these
 * functions do nothing.
 */
#pragma once

namespace StatusLed {
  void begin();      // call first in setup(): starts the boot blink
  void setReady();   // setup() finished and the guitar input runs
}
