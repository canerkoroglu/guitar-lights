/*
 * AudioInput.h — Phase 1 guitar input (readme.md).
 *
 * ADC1 on GPIO34 is sampled by the I2S peripheral straight into DMA
 * buffers, so sample timing is set by hardware, not by loop(), LED
 * updates, or Wi-Fi. A task on core 1 removes DC, computes statistics,
 * keeps the latest samples for a scope view, and feeds AudioDsp.
 *
 * This is the sole audio source: the physical guitar input is sampled
 * continuously through the analog buffer on GPIO34.
 */
#pragma once
#include <Arduino.h>

namespace AudioInput {
  constexpr uint32_t SAMPLE_RATE = 16000;   // Hz, nominal
  constexpr float    ACTUAL_RATE = 15937.5f; // Hz: I2S 32000 * 255/256, halved (measured)
  constexpr int      ADC_GPIO    = 34;      // ADC1_CH6: input-only, usable with Wi-Fi on
  constexpr size_t   SCOPE_LEN   = 512;     // samples kept for the scope (32 ms)

  struct Stats {
    bool     running;
    float    sampleRate;    // measured, Hz
    float    dcV;           // mean input voltage, should sit near the 1.65 V bias
    float    minV, maxV;    // extremes over the last window
    float    p2pV;          // peak-to-peak
    float    rmsV;          // RMS after DC removal
    float    rmsDb;          // RMS relative to the DSP full-scale reference
    uint32_t clipped;       // samples within 8 raw counts of an ADC rail
    uint32_t outOfRange;     // samples outside the calibrated accurate range
    float    zeroCrossHz;   // upward zero crossings per second (signal diagnostic, not pitch)
    uint16_t rawLo, rawHi;  // raw limits of the accurate range (150..2450 mV)
    uint32_t updatedAtMs;   // time of the latest published sample window
  };

  bool   begin();
  Stats  stats();                           // latest 250 ms window, thread-safe copy
  size_t scope(uint16_t* out, size_t n);    // most recent raw samples, oldest first
}
