/*
 * IdleTimer — true once nothing has happened for a while. Used for the
 * silence effect (no playing) and for switching Wi-Fi off (no clients).
 *
 * Plain C++ (no Arduino), so it also runs in host unit tests.
 */
#pragma once
#include <cstdint>

class IdleTimer {
public:
  // Call regularly. active = something is happening now. timeoutMs 0 = never idle.
  bool update(uint32_t now, bool active, uint32_t timeoutMs) {
    if (active || !started_) { last_ = now; started_ = true; idle_ = false; }
    // Stays idle until activity, so it cannot flip back when millis() wraps.
    if (!active && timeoutMs && now - last_ >= timeoutMs) idle_ = true;
    if (!timeoutMs) idle_ = false;
    return idle_;
  }
  void restart() { started_ = false; idle_ = false; }

private:
  uint32_t last_    = 0;
  bool     started_ = false, idle_ = false;
};
