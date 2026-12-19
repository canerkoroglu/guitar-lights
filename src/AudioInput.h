/*
 * AudioInput.h — Phase 1 guitar input (readme.md).
 *
 * One ADC1 pin is sampled by hardware straight into DMA buffers, so sample
 * timing is set by hardware, not by loop(), LED updates, or Wi-Fi:
 *   ESP32 (DevKit)        GPIO34, I2S peripheral in built-in ADC mode
 *   ESP32-S3 (XIAO S3)    GPIO1 (pin D0), ADC digital controller DMA
 * A task on core 1 removes DC, computes statistics, keeps the latest
 * samples for a scope view, and feeds AudioDsp.
 *
 * This is the sole audio source: the physical guitar input is sampled
 * continuously through the analog buffer.
 */
#pragma once
#include <Arduino.h>

// Guitar input pin as printed on the board, for the web page and serial log.
#if CONFIG_IDF_TARGET_ESP32S3
#define AUDIO_INPUT_PIN_LABEL "D0 / GPIO1"
#else
#define AUDIO_INPUT_PIN_LABEL "GPIO34"
#endif

namespace AudioInput {
  constexpr uint32_t SAMPLE_RATE = 16000;   // Hz, nominal
#if CONFIG_IDF_TARGET_ESP32S3
  constexpr float    ACTUAL_RATE = 16025.6f; // Hz: 5 MHz / 78 / 2 = 32051 Hz, halved (measured 16022-16030)
  constexpr int      ADC_GPIO    = 1;       // XIAO pin D0 = ADC1_CH0, usable with Wi-Fi on
  // Range Espressif specifies for the ESP32-S3 ADC at 11 dB attenuation.
  constexpr float    ACCURATE_LO_V = 0.000f;
  constexpr float    ACCURATE_HI_V = 3.100f;
#elif CONFIG_IDF_TARGET_ESP32
  constexpr float    ACTUAL_RATE = 15937.5f; // Hz: I2S 32000 * 255/256, halved (measured)
  constexpr int      ADC_GPIO    = 34;      // ADC1_CH6: input-only, usable with Wi-Fi on
  // Range Espressif specifies for the ESP32 ADC at 11 dB attenuation.
  constexpr float    ACCURATE_LO_V = 0.150f;
  constexpr float    ACCURATE_HI_V = 2.450f;
#else
#error "Guitar input supports ESP32 and ESP32-S3 only (C3/C6 have no FPU for the DSP)"
#endif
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
    uint16_t rawLo, rawHi;  // raw limits of the accurate range (ACCURATE_LO_V..HI_V)
    uint32_t updatedAtMs;   // time of the latest published sample window
    uint32_t restarts;      // ADC restarts since boot (after read failures, or requested)
  };

  bool   begin();
  void   requestRestart();                  // diagnostic: restart the ADC as after read failures
  Stats  stats();                           // latest 250 ms window, thread-safe copy
  size_t scope(uint16_t* out, size_t n);    // most recent raw samples, oldest first
}
