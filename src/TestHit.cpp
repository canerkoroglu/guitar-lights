#include "TestHit.h"

namespace {
constexpr uint32_t RING_MS = 1000;
uint32_t startedAt = 0;
int      note      = -1;
bool     pending   = false;
}  // namespace

void TestHit::trigger(int midi) {
  note      = constrain(midi, 24, 108);
  startedAt = millis();
  pending   = true;
}

void TestHit::apply(AudioFeatures& a, uint32_t now) {
  if (note < 0 || now - startedAt >= RING_MS) return;
  if (pending) {
    a.attackDetected = true;
    a.attackStrength = 0.9f;
    pending = false;
  }
  a.level         = fmaxf(a.level, 0.9f * (1.0f - (now - startedAt) / (float)RING_MS));
  // Bands as for a real note: the fundamental's band rings, the pick click fades fast.
  const float t = (now - startedAt) / (float)RING_MS;
  a.low  = fmaxf(a.low,  (note < 59 ? 0.8f : 0.0f) * (1.0f - t));
  a.mid  = fmaxf(a.mid,  (note < 59 ? 0.5f : 0.8f) * (1.0f - t));
  a.high = fmaxf(a.high, (note < 71 ? 0.8f : 1.0f) * fmaxf(0.0f, 1.0f - t * 3.0f));
  a.pitchValid    = true;
  a.midiNote      = note;
  a.note          = note;
  a.cents         = 0.0f;
  a.pitchVelocity = 0.0f;
}
