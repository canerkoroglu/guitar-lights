#include "AudioInput.h"
#if CONFIG_IDF_TARGET_ESP32
#include <driver/i2s.h>
#endif
#include <driver/adc.h>
#include <esp_adc_cal.h>
#include <esp_task_wdt.h>
#include <math.h>
#include "Config.h"
#include "AudioDsp.h"

/*
 * Both chips sample faster than 16 kHz and average groups of samples down
 * to ~16 kHz, which lowers the ADC's own noise: the ESP32 runs at 32 kHz
 * (pairs), the ESP32-S3 at 80.6 kHz (groups of AudioInput::OVERSAMPLE = 5).
 *
 * ESP32-S3 (XIAO ESP32S3): the S3 has no I2S built-in ADC mode, so the ADC
 * digital controller writes 4-byte results (12-bit data, unit, channel)
 * into DMA. Results from any other unit/channel are dropped. A group can
 * straddle two reads, so a partial group is carried over. The driver
 * reports ESP_ERR_INVALID_STATE with valid data when its buffer overflowed;
 * that still counts as a successful read.
 *
 * ESP32 I2S built-in ADC notes (Arduino-ESP32 2.0.14 / IDF 4.4), measured
 * on the ESP32 DevKit:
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

constexpr size_t         DMA_LEN   = 512;              // raw samples per read (6.3 ms S3, 16 ms ESP32)
constexpr uint32_t       WINDOW_US = 250000;           // statistics window
// Failed reads in a row restart the ADC. On the S3 a flash write (saving
// settings) sometimes stalls it for good: both cores stop for longer than the
// ~16 ms the driver's DMA buffers hold. Data normally arrives every ~3 ms, so
// 40 ms without any is a stall. The first timeout may only be the write itself,
// the second cannot, so a stall costs ~0.1 s of audio.
#if CONFIG_IDF_TARGET_ESP32S3
constexpr uint32_t       READ_TIMEOUT_MS = 40;
constexpr uint8_t        RECOVERY_ERRORS = 2;
#else
constexpr uint32_t       READ_TIMEOUT_MS = 100;        // data every 16 ms; ~0.3 s
constexpr uint8_t        RECOVERY_ERRORS = 3;
#endif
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
SemaphoreHandle_t startedSem   = nullptr;   // audio task -> begin(): ADC start result
bool              startOk      = false;
volatile bool     restartRequested = false;
uint32_t          restarts     = 0;

float rawToV(int raw) {
  return esp_adc_cal_raw_to_voltage((uint32_t)constrain(raw, 0, 4095), &cal) / 1000.0f;
}

// ---- ADC capture backends ----------------------------------------------
// startAdc() / stopAdc() own the hardware; readBlock() blocks for up to
// READ_TIMEOUT and fills `out` with ~16 kHz samples (averaged groups), at
// most DMA_LEN / 2 of them. It returns false on a driver error or timeout.

#if CONFIG_IDF_TARGET_ESP32S3

constexpr adc1_channel_t CHANNEL     = ADC1_CHANNEL_0;   // GPIO1, XIAO pin D0
constexpr uint32_t       RESULT_SIZE = SOC_ADC_DIGI_RESULT_BYTES;   // 4 bytes per sample
constexpr uint32_t       FRAME_BYTES = 1024;             // DMA interrupt every 256 samples (3.2 ms)
constexpr uint32_t       STORE_BYTES = 16 * FRAME_BYTES; // driver buffer, 51 ms
constexpr uint32_t       N_AVG       = AudioInput::OVERSAMPLE;
int groupSum = 0;        // partial group carried over between reads
uint32_t groupLen = 0;

bool startAdc() {
  groupSum = 0;
  groupLen = 0;
  adc_digi_init_config_t init = {};
  init.max_store_buf_size = STORE_BYTES;
  init.conv_num_each_intr = FRAME_BYTES;
  init.adc1_chan_mask     = BIT(CHANNEL);
  init.adc2_chan_mask     = 0;
  if (adc_digi_initialize(&init) != ESP_OK) return false;

  adc_digi_pattern_config_t pattern = {};
  pattern.atten     = ADC_ATTEN_DB_11;
  pattern.channel   = CHANNEL;
  pattern.unit      = 0;                                 // 0 = ADC1 in the pattern table
  pattern.bit_width = SOC_ADC_DIGI_MAX_BITWIDTH;

  adc_digi_configuration_t cfg = {};
  cfg.conv_limit_en  = false;
  cfg.conv_limit_num = 250;
  cfg.pattern_num    = 1;
  cfg.adc_pattern    = &pattern;
  cfg.sample_freq_hz = AudioInput::ADC_RAW_HZ;
  cfg.conv_mode      = ADC_CONV_SINGLE_UNIT_1;
  cfg.format         = ADC_DIGI_OUTPUT_FORMAT_TYPE2;
  if (adc_digi_controller_configure(&cfg) != ESP_OK || adc_digi_start() != ESP_OK) {
    adc_digi_deinitialize();
    return false;
  }
  return true;
}

void stopAdc() {
  adc_digi_stop();
  adc_digi_deinitialize();
}

bool readBlock(uint16_t* out, size_t& count) {
  static uint8_t buf[DMA_LEN * RESULT_SIZE];
  uint32_t bytes = 0;
  const esp_err_t r = adc_digi_read_bytes(buf, sizeof(buf), &bytes, READ_TIMEOUT_MS);
  count = 0;
  if ((r != ESP_OK && r != ESP_ERR_INVALID_STATE) || bytes == 0) return false;

  for (uint32_t i = 0; i + RESULT_SIZE <= bytes; i += RESULT_SIZE) {
    const adc_digi_output_data_t* d = reinterpret_cast<const adc_digi_output_data_t*>(&buf[i]);
    if (d->type2.unit != 0 || d->type2.channel != CHANNEL) continue;
    groupSum += d->type2.data;
    if (++groupLen < N_AVG) continue;
    if (count < DMA_LEN / 2) out[count++] = (uint16_t)((groupSum + N_AVG / 2) / N_AVG);
    groupSum = 0;
    groupLen = 0;
  }
  return true;
}

#else  // ESP32: I2S peripheral in built-in ADC mode

constexpr i2s_port_t     I2S_PORT  = I2S_NUM_0;
constexpr adc1_channel_t CHANNEL   = ADC1_CHANNEL_6;   // GPIO34

i2s_config_t makeI2sConfig() {
  i2s_config_t cfg = {};
  cfg.mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_ADC_BUILT_IN);
  cfg.sample_rate          = AudioInput::SAMPLE_RATE * 2;   // pairs are averaged
  cfg.bits_per_sample      = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format       = I2S_CHANNEL_FMT_ONLY_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1;
  cfg.dma_buf_count        = 4;
  cfg.dma_buf_len          = DMA_LEN;
  cfg.use_apll             = false;
  return cfg;
}

bool startAdc() {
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

void stopAdc() {
  i2s_adc_disable(I2S_PORT);
  i2s_driver_uninstall(I2S_PORT);
}

bool readBlock(uint16_t* out, size_t& count) {
  static uint16_t dma[DMA_LEN];
  size_t bytes = 0;
  const esp_err_t r = i2s_read(I2S_PORT, dma, sizeof(dma), &bytes, pdMS_TO_TICKS(READ_TIMEOUT_MS));
  count = 0;
  if (r != ESP_OK || bytes == 0) return false;

  // 32 kHz -> 16 kHz: average each pair. Top 4 bits carry the channel number.
  count = bytes / (2 * sizeof(uint16_t));
  for (size_t i = 0; i < count; i++) {
    out[i] = ((dma[2 * i] & 0x0FFF) + (dma[2 * i + 1] & 0x0FFF) + 1) / 2;
  }
  return true;
}

#endif

bool restartAdc() {
  stopAdc();
  return startAdc();
}

void audioTask(void*) {
  static uint16_t block[DMA_LEN / 2];
  static float    ac[DMA_LEN / 2];

  // This task owns the ADC. The IDF's ADC lock is a mutex taken when the ADC
  // starts and given back when it stops, so start and stop must run in the
  // same task: stopping from here an ADC that setup() started asserts.
  startOk = startAdc();
  xSemaphoreGive(startedSem);
  if (!startOk) { vTaskDelete(nullptr); return; }

  float    dcX = 0.0f, dcY = 0.0f;
  bool     primed = false, above = false;
  uint32_t n = 0, clipped = 0, outOfRange = 0, crossings = 0;
  uint8_t consecutiveErrors = 0;
  uint16_t mn = 4095, mx = 0;
  double   sum = 0.0, sumSq = 0.0;
  uint32_t winStart = micros();

  // Watched by the task watchdog (period set in main.cpp). One pass of this
  // loop takes at most READ_TIMEOUT_MS plus an ADC restart, well under it.
  esp_task_wdt_add(nullptr);

  auto recover = [&]() {
    const bool recovered = restartAdc();
    restarts++;
    consecutiveErrors = 0;
    if (!recovered) vTaskDelay(pdMS_TO_TICKS(250));
    dcX = dcY = 0.0f;
    primed = above = false;
    n = clipped = outOfRange = crossings = 0;
    mn = 4095;
    mx = 0;
    sum = sumSq = 0.0;
    winStart = micros();
  };

  for (;;) {
    esp_task_wdt_reset();
    if (restartRequested) {
      restartRequested = false;
      recover();
      continue;
    }
    size_t count = 0;
    if (!readBlock(block, count)) {
      if (++consecutiveErrors >= RECOVERY_ERRORS) recover();
      continue;
    }
    consecutiveErrors = 0;
    if (count == 0) continue;   // only part of a group arrived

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
      s.restarts    = restarts;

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
  esp_adc_cal_characterize(ADC_UNIT_1, ADC_ATTEN_DB_11, ADC_WIDTH_BIT_12, 1100, &cal);
  // Raw limits of the range Espressif specifies as accurate at 11 dB.
  while (rawLo < 4095 && rawToV(rawLo) < ACCURATE_LO_V) rawLo++;
  while (rawHi > 0 && rawToV(rawHi) > ACCURATE_HI_V) rawHi--;

  // Bias point is the circuit's expected DC midpoint; full scale is the
  // available positive ADC swing above that midpoint.
  biasRaw = rawLo;
  while (biasRaw < rawHi && rawToV(biasRaw) < 1.650f) biasRaw++;
  fullScaleLsb = (float)(rawHi - biasRaw);
  AudioDsp::begin(ACTUAL_RATE, fullScaleLsb);   // clean swing above bias

  // The task starts the ADC itself (see audioTask) and reports back.
  startedSem = xSemaphoreCreateBinary();
  if (!startedSem) return false;
  if (xTaskCreatePinnedToCore(audioTask, "audio", 4096, nullptr, 3, nullptr, 1) != pdPASS) return false;
  if (xSemaphoreTake(startedSem, pdMS_TO_TICKS(2000)) != pdTRUE) return false;
  return startOk;
}

void AudioInput::requestRestart() { restartRequested = true; }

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
