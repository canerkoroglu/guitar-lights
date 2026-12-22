#include "AudioDsp.h"
#include "AudioAnalyzer.h"

namespace {

AudioAnalyzer      analyzer;
float              fs  = 16000.0f;
float              cpu = 0.0f;
portMUX_TYPE       mux = portMUX_INITIALIZER_UNLOCKED;
AudioDsp::Snapshot published = {};

}  // namespace

void AudioDsp::begin(float sampleRate, float fullScaleLsb) {
  fs = sampleRate;
  analyzer.configure(sampleRate, fullScaleLsb);
}

void AudioDsp::process(const float* ac, size_t n, const Settings& s) {
  const uint32_t t0 = micros();

  AnalyzerParams p;
  p.autoGate  = s.autoGate;
  p.gateDb    = s.gateDb;
  p.fullDb    = s.fullDb;
  p.releaseMs = s.releaseMs;
  p.attackDb  = s.attackDb;
  p.pitchConf = s.pitchConf / 100.0f;
  analyzer.process(ac, n, p);

  // Share of real time spent here (n samples arrive every n/fs seconds).
  const float us = (float)(micros() - t0);
  cpu += (100.0f * us / (n * 1e6f / fs) - cpu) * 0.05f;

  const AnalyzerOutput& o = analyzer.output();
  const Snapshot out = {o.level, o.db, o.gateDb, o.noiseDb, o.rise, o.attacks, o.attackStrength,
                        o.pitch.valid, o.pitch.midi, o.pitch.midiNote, o.pitch.cents,
                        o.pitch.confidence, o.velocity,
                        {o.band[0], o.band[1], o.band[2]}, cpu};
  portENTER_CRITICAL(&mux);
  published = out;
  portEXIT_CRITICAL(&mux);
}

AudioDsp::Snapshot AudioDsp::snapshot() {
  portENTER_CRITICAL(&mux);
  Snapshot s = published;
  portEXIT_CRITICAL(&mux);
  return s;
}
