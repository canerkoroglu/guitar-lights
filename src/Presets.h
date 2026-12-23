/*
 * Presets.h — one-tap looks: the built-in ones, up to USER_SLOTS saved by the
 * user, and which of them are favorites.
 *
 * A preset sets only the effect, speed, trail, static color and note
 * colors. It never touches power, brightness, pitch range, Reverse, or
 * audio analysis settings (noise gate, full scale, release, attack threshold).
 *
 * Applied through ConfigStore::fromJson with the same deferred save as the
 * web page, so the mode button can cycle them without a phone. The button
 * goes through the favorites only, once there are any.
 *
 * Ids: built-in presets are 0, 1, 2, ... in table order (only ever appended);
 * the user's own are USER_BASE + slot. Own presets and favorites are kept in
 * their own NVS namespace, so "Reset settings" does not touch them.
 */
#pragma once
#include <Arduino.h>

namespace Presets {
  constexpr int    USER_BASE      = 100;
  constexpr int    USER_SLOTS     = 8;
  constexpr size_t NAME_MAX_BYTES = 40;   // UTF-8: accented letters take 2 bytes

  void   begin();                // load own presets and favorites
  int    builtInCount();
  String name(int id);           // "" if there is no such preset
  String look(int id);           // the settings it applies, as JSON; "" if there is no such preset
  bool   apply(int id);          // false if there is no such preset
  int    current();              // last preset applied since boot, -1 if none
  int    next();                 // what the mode button applies next

  bool   isFavorite(int id);
  bool   setFavorite(int id, bool on);

  // Saves the current look under this name (replacing one of the same name).
  // Returns its id, or -1 with err = "name", "full" or "flash".
  int    saveCurrent(const String& name, const char*& err);
  bool   remove(int id);         // own presets only
}
