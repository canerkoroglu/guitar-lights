/*
 * Restart.h — a planned restart shortly from now, so that a reply still
 * reaches the web page (after a Wi-Fi password change or a firmware update).
 */
#pragma once

namespace Restart {
  void schedule();
  void loop();   // call from loop(): saves pending settings, then restarts
}
