#include "AudioInput.h"
#include <driver/i2s.h>
#include <driver/adc.h>
#include <esp_adc_cal.h>
#include <math.h>
#include "Config.h"
#include "AudioDsp.h"

/*
 * ESP32 I2S built-in ADC notes (Arduino-ESP32 2.0.14 / IDF 4.4), measured
 * on this board:
 *
 * - The I2S master clock divider is 8 bits. In ADC mode the driver needs
 *   160 MHz / (rate * 32), which only fits for rates >= ~19.6 kHz; at
 *   16 kHz it silently wraps (312 -> 56) and the ADC runs at ~89 kHz.
 *   So I2S runs at 32 kHz and pairs of samples are averaged to 16 kHz.
 *   Averaging also lowers ADC noise.
 * - Samples arrive swapped in pairs (an edge reads H H L H L L).
 *   Averaging each pair makes the order irrelevant.
 * - Data is not inverted (pull-up reads 4095, pull-down reads 0).
 * - Actual I2S rate is 31875 Hz (32000 * 255/256), so the output is
 *   ~15.94 kHz. Stats::sampleRate reports the measured value; DSP should
 *   use it rather than the nominal SAMPLE_RATE.
 */

namespace {

constexpr i2s_port_t     I2S_PORT  = I2S_NUM_0;
constexpr adc1_channel_t CHANNEL   = ADC1_CHANNEL_6;   // GPIO34
constexpr uint32_t       I2S_RATE  = AudioInput::SAMPLE_RATE * 2;
constexpr size_t         DMA_LEN   = 512;              // raw samples per DMA buffer (16 ms)
constexpr uint32_t       WINDOW_US = 250000;           // statistics window
constexpr TickType_t     READ_TIMEOUT = pdMS_TO_TICKS(500);
constexpr uint8_t        RECOVERY_ERRORS = 3;
constexpr uint16_t       ADC_RAIL_MARGIN = 8;
constexpr float          DC_POLE   = 0.995f;           // DC blocker, ~13 Hz corner at 16 kHz
constexpr float          ZC_HYST   = 12.0f;            // raw LSB hysteresis for zero crossings

esp_adc_cal_characteristics_t cal;
portMUX_TYPE      mux = portMUX_INITIALIZER_UNLOCKED;
AudioInput::Stats published = {};
uint16_t          ring[AudioInput::SCOPE_LEN] = {};
size_t            ringPos = 0;
uint16_t          rawLo = 0, rawHi = 4095;
uint16_t          biasRaw = 0;
float             fullScaleLsb = 1.0f;

float rawToV(int raw) {
  return esp_adc_cal_raw_to_voltage((uint32_t)constrain(raw, 0, 4095), &cal) / 1000.0f;
}

i2s_config_t makeI2sConfig() {
  i2s_config_t cfg = {};
  cfg.mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_ADC_BUILT_IN);
  cfg.sample_rate          = I2S_RATE;
  cfg.bits_per_sample      = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format       = I2S_CHANNEL_FMT_ONLY_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1;
  cfg.dma_buf_count        = 4;
  cfg.dma_buf_len          = DMA_LEN;
  cfg.use_apll             = false;
  return cfg;
}

bool startI2s() {
  const i2s_config_t cfg = makeI2sConfig();
  if (i2s_driver_install(I2S_PORT, &cfg, 0, nullptr) != ESP_OK) return false;
  if (adc1_config_channel_atten(CHANNEL, ADC_ATTEN_DB_11) != ESP_OK ||
      i2s_set_adc_mode(ADC_UNIT_1, CHANNEL) != ESP_OK ||
      i2s_adc_enable(I2S_PORT) != ESP_OK) {
    i2s_adc_disable(I2S_PORT);
    i2s_driver_uninstall(I2S_PORT);
    return false;
  }
  return true;
}

bool restartI2s() {
  i2s_adc_disable(I2S_PORT);
  i2s_driver_uninstall(I2S_PORT);
  return startI2s();
}

void audioTask(void*) {
  static uint16_t dma[DMA_LEN];
  static uint16_t block[DMA_LEN / 2];
  static float    ac[DMA_LEN / 2];

  float    dcX = 0.0f, dcY = 0.0f;
  bool     primed = false, above = false;
  uint32_t n = 0, clipped = 0, outOfRange = 0, crossings = 0;
  uint8_t consecutiveErrors = 0;
  uint16_t mn = 4095, mx = 0;
  double   sum = 0.0, sumSq = 0.0;
  uint32_t winStart = micros();

  for (;;) {
    size_t bytes = 0;
    const esp_err_t readResult = i2s_read(I2S_PORT, dma, sizeof(dma), &bytes, READ_TIMEOUT);
    if (readResult != ESP_OK || bytes == 0) {
      if (++consecutiveErrors >= RECOVERY_ERRORS) {
        const bool recovered = restartI2s();
        consecutiveErrors = 0;
        if (!recovered) vTaskDelay(pdMS_TO_TICKS(250));
        dcX = dcY = 0.0f;
        primed = above = false;
        n = clipped = outOfRange = crossings = 0;
        mn = 4095;
        mx = 0;
        sum = sumSq = 0.0;
        winStart = micros();
      }
      continue;
    }
    consecutiveErrors = 0;

    // 32 kHz -> 16 kHz: average each pair. Top 4 bits carry the channel number.
    const size_t count = bytes / (2 * sizeof(uint16_t));
    for (size_t i = 0; i < count; i++) {
      block[i] = ((dma[2 * i] & 0x0FFF) + (dma[2 * i + 1] & 0x0FFF) + 1) / 2;
    }

    const Settings settings = ConfigStore::snapshot();

    for (size_t i = 0; i < count; i++) {
      const uint16_t raw = block[i];

      // DC removal: one-pole high-pass, y[n] = x[n] - x[n-1] + R * y[n-1]
      const float x = raw;
      if (!primed) { dcX = x; primed = true; }
      const float y = x - dcX + DC_POLE * dcY;
      dcX = x;
      dcY = y;
      ac[i] = y;

      if (raw < mn) mn = raw;
      if (raw > mx) mx = raw;
      if (raw <= ADC_RAIL_MARGIN || raw >= 4095 - ADC_RAIL_MARGIN) clipped++;
      if (raw < rawLo || raw > rawHi) outOfRange++;
      sum   += raw;
      sumSq += (double)y * y;

      if (!above && y > ZC_HYST)      { above = true; crossings++; }
      else if (above && y < -ZC_HYST) { above = false; }
    }
    n += count;

    AudioDsp::process(ac, count, settings);

    portENTER_CRITICAL(&mux);
    for (size_t i = 0; i < count; i++) {
      ring[ringPos] = block[i];
      ringPos = (ringPos + 1) % AudioInput::SCOPE_LEN;
    }
    portEXIT_CRITICAL(&mux);

    const uint32_t now = micros();
    if (now - winStart >= WINDOW_US && n > 0) {
      const float secs = (now - winStart) / 1e6f;
      const int   mean = (int)lround(sum / n);
      // Local volts-per-LSB around the operating point, to convert RMS.
      const float vPerLsb = (rawToV(mean + 100) - rawToV(mean - 100)) / 200.0f;

      AudioInput::Stats s;
      s.running     = true;
      s.sampleRate  = n / secs;
      s.dcV         = rawToV(mean);
      s.minV        = rawToV(mn);
      s.maxV        = rawToV(mx);
      s.p2pV        = s.maxV - s.minV;
      s.rmsV        = sqrtf((float)(sumSq / n)) * vPerLsb;
      s.rmsDb       = 20.0f * log10f((sqrtf((float)(sumSq / n)) + 1e-3f) / fullScaleLsb);
      s.clipped     = clipped;
      s.outOfRange  = outOfRange;
      s.zeroCrossHz = crossings / secs;
      s.rawLo       = rawLo;
      s.rawHi       = rawHi;
      s.updatedAtMs = millis();

      portENTER_CRITICAL(&mux);
      published = s;
      portEXIT_CRITICAL(&mux);

      n = clipped = outOfRange = crossings = 0;
      mn = 4095;
      mx = 0;
      sum = sumSq = 0.0;
      winStart = now;
    }
  }
}

}  // namespace

bool AudioInput::begin() {
  if (!startI2s()) return false;

  esp_adc_cal_characterize(ADC_UNIT_1, ADC_ATTEN_DB_11, ADC_WIDTH_BIT_12, 1100, &cal);
  // Raw limits of the range Espressif specifies as accurate at 11 dB.
  while (rawLo < 4095 && rawToV(rawLo) < 0.150f) rawLo++;
  while (rawHi > 0 && rawToV(rawHi) > 2.450f) rawHi--;

  // Bias point is the circuit's expected DC midpoint; full scale is the
  // available positive ADC swing above that midpoint.
  biasRaw = rawLo;
  while (biasRaw < rawHi && rawToV(biasRaw) < 1.650f) biasRaw++;
  const float lsbPerVolt = (rawHi - rawLo) / (2.450f - 0.150f);
  fullScaleLsb = (float)(rawHi - biasRaw);
  AudioDsp::begin(ACTUAL_RATE, fullScaleLsb);   // clean swing above bias

  if (xTaskCreatePinnedToCore(audioTask, "audio", 4096, nullptr, 3, nullptr, 1) != pdPASS) {
    i2s_adc_disable(I2S_PORT);
    i2s_driver_uninstall(I2S_PORT);
    return false;
  }
  return true;
}

AudioInput::Stats AudioInput::stats() {
  portENTER_CRITICAL(&mux);
  Stats s = published;
  portEXIT_CRITICAL(&mux);
  s.running = s.updatedAtMs != 0 && (uint32_t)(millis() - s.updatedAtMs) <= 750;
  return s;
}

size_t AudioInput::scope(uint16_t* out, size_t n) {
  if (n > SCOPE_LEN) n = SCOPE_LEN;
  portENTER_CRITICAL(&mux);
  const size_t start = (ringPos + SCOPE_LEN - n) % SCOPE_LEN;
  for (size_t i = 0; i < n; i++) out[i] = ring[(start + i) % SCOPE_LEN];
  portEXIT_CRITICAL(&mux);
  return n;
}
