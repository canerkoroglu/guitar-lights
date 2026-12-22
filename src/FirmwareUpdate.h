/*
 * FirmwareUpdate.h — new firmware over Wi-Fi (POST /api/update).
 *
 * The image is written to the second app slot while the running firmware
 * stays untouched, checked, and only then made the one to boot. A broken or
 * interrupted upload therefore changes nothing.
 *
 * The first boot of a new image is a trial: it is confirmed once the board
 * has run normally for CONFIRM_MS. If it restarts before that (a crash, the
 * watchdog, or power removed), the bootloader goes back to the old firmware.
 */
#pragma once
#include <Arduino.h>

namespace FirmwareUpdate {
  constexpr uint32_t CONFIRM_MS = 10000;

  // Upload, in this order. Each returns false on an error; see error().
  bool        start(size_t size);
  bool        write(const uint8_t* data, size_t n);
  bool        finish();               // checks the image and selects it for the next boot
  void        cancel(const char* why);
  const char* error();                // "" if none

  void        onProgress(void (*fn)(uint8_t percent));   // called while writing

  bool        onTrial();              // running a new image that is not confirmed yet
  void        loop(bool healthy);     // confirms the image once healthy for long enough
}
