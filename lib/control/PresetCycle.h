/*
 * PresetCycle — which preset the mode button applies next.
 *
 * Plain C++ (no Arduino), so it also runs in host unit tests.
 */
#pragma once
#include <cstddef>

// The id after `current` in ids[0..n-1], wrapping around. If `current` is not
// in the list (nothing applied yet, or not a favorite): the first one.
// -1 for an empty list.
inline int nextPreset(const int* ids, size_t n, int current) {
  if (!n) return -1;
  for (size_t i = 0; i < n; i++) {
    if (ids[i] == current) return ids[(i + 1) % n];
  }
  return ids[0];
}
