/*
 * Guitar Reactive RGB LED System — Seeed XIAO ESP32S3 (or ESP32-WROOM-32 DevKit)
 * ------------------------------------------------------------------
 * Current stage: Phase 1 analog guitar input (+ Phase 0 LEDs, Wi-Fi portal).
 *
 * Boot:
 *   1. Load settings from NVS (or defaults).
 *   2. Start Wi-Fi access point "GuitarRGB" and the web control page.
 *
 * Connect a phone/laptop to the "GuitarRGB" Wi-Fi network, then open
 * http://192.168.4.1/  (or http://guitar.local/ on macOS/iOS).
 *
 * Audio path: guitar input -> ADC1 DMA (XIAO D0 / DevKit GPIO34) -> DC removal -> AudioDsp
 * -> AudioFeatures -> EffectEngine.
 *
 * USB serial commands (one per line; 115200 baud on the DevKit, any on the XIAO):
 *   {json}  apply settings, same format as POST /api/config
 *   cfg     print current settings
 *   presets list the presets;  preset N  apply one
 *   leds    print the LED buffer as hex, LED 0 first
 *   feat    print audio features (level, dB, attacks, pitch)
 *   adc     print guitar input statistics
 *   scope   print the latest 512 raw ADC samples (blocks loop ~0.2 s)
 *   pull up|down|off  weak pull on the guitar input pin, to test the ADC
 *                     with nothing connected (XIAO; GPIO34 has no pulls)
 *   adcrestart  restart the guitar input ADC, as after read failures
 *   hit [N] synthetic pick on MIDI note N (default 52 = E3), ringing for
 *           1 s: tries the audio effects without a guitar
 *   wdtest  stall loop() to test the watchdog: the chip restarts after
 *           WDT_TIMEOUT_S and the next boot reports reset reason task_wdt
 *
 * Watchdog: if loop() or the audio task stops running for WDT_TIMEOUT_S the
 * chip restarts. The reason of the last restart is printed at boot, in the
 * heartbeat (rst=...) and on the web page (System card); see ResetReason.h.
 *
 * Onboard LED (XIAO): blinks while booting, steady when ready, a short
 * flash every 10 s while a phone/laptop is on the Wi-Fi AP (StatusLed.h).
 *
 * Wiring (readme.md pin plan):
 *   XIAO D10 (GPIO9) / DevKit GPIO18 --[330ohm]--> WS2812B DIN  (resistor near first LED)
 *   XIAO D0 (GPIO1)  / DevKit GPIO34 <-- analog buffer output
 *   External 5V -------------> WS2812B 5V     (1000uF across 5V/GND)
 *   GND (common with ESP32) -> WS2812B GND
 */

#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <FastLED.h>
#include <esp_task_wdt.h>
#include "Config.h"
#include "AudioFeatures.h"
#include "AudioDsp.h"
#include "AudioInput.h"
#include "EffectEngine.h"
#include "WebPortal.h"
#include "Presets.h"
#include "TunerMode.h"
#include "StatusLed.h"
#include "ResetReason.h"

// ---- Hardware ----
#if CONFIG_IDF_TARGET_ESP32S3
static constexpr uint8_t  LED_DATA_PIN = 9;    // XIAO D10 = GPIO9 -> WS2812B DIN
#define LED_PIN_LABEL "D10 / GPIO9"
#else
static constexpr uint8_t  LED_DATA_PIN = 18;   // GPIO18 -> WS2812B DIN
#define LED_PIN_LABEL "GPIO18"
#endif
#define LED_TYPE     WS2812B
#define COLOR_ORDER  GRB

// ---- Wi-Fi access point (password must be >= 8 characters) ----
static const char* AP_SSID   = "GuitarRGB";
static const char* AP_PASS   = "guitarled";
static const char* MDNS_NAME = "guitar";       // http://guitar.local/

static constexpr uint32_t FRAME_MS     = 16;   // ~60 FPS
static constexpr uint32_t HEARTBEAT_MS = 5000;

// Task watchdog period. Longer than the worst case loop() can legitimately
// block: the web server waits up to 5 s for a slow client.
static constexpr uint32_t WDT_TIMEOUT_S = 8;

// Serial "hit": a synthetic pick that rings for FAKE_HIT_MS, mixed into the
// audio features, so audio effects can be tried without playing.
static constexpr uint32_t FAKE_HIT_MS = 1000;
static uint32_t fakeHitAt      = 0;
static int      fakeHitNote    = -1;
static bool     fakeHitPending = false;

// Sized for the longest strip; Settings::ledCount says how many are fitted.
// FastLED always sends the whole buffer and LEDs past ledCount stay black.
CRGB         leds[MAX_LED_COUNT];
EffectEngine engine;
uint8_t      activeLeds = 0;   // ledCount the engine was started with

static void printAdc() {
  const AudioInput::Stats a = AudioInput::stats();
  Serial.printf("adc running=%d rate=%.0f dc=%.3f min=%.3f max=%.3f p2p=%.3f rms=%.4f rmsDb=%.1f "
                "rail=%u outOfRange=%u zc=%.1f lo=%u hi=%u restarts=%u\n",
                a.running, a.sampleRate, a.dcV, a.minV, a.maxV, a.p2pV, a.rmsV,
                a.rmsDb, (unsigned)a.clipped, (unsigned)a.outOfRange,
                a.zeroCrossHz, a.rawLo, a.rawHi, (unsigned)a.restarts);
}

static void handleSerial() {
  static String line;
  while (Serial.available()) {
    char ch = (char)Serial.read();
    if (ch == '\r') continue;
    if (ch != '\n') {
      if (line.length() < 1024) line += ch;
      continue;
    }
    line.trim();
    if (line.startsWith("{")) {
      String err;
      if (ConfigStore::fromJson(line, err)) {
        ConfigStore::save();
        Serial.println(F("ok"));
      } else {
        Serial.printf("error %s\n", err.c_str());
      }
    } else if (line == "cfg") {
      Serial.println(ConfigStore::toJson());
    } else if (line == "presets") {
      for (size_t i = 0; i < Presets::count(); i++) Serial.printf("%u %s\n", (unsigned)i, Presets::name(i));
    } else if (line.startsWith("preset ")) {
      const size_t i = (size_t)line.substring(7).toInt();
      if (Presets::apply(i)) Serial.printf("preset %s\n", Presets::name(i));
      else                   Serial.println(F("error no such preset"));
    } else if (line == "leds") {
      for (uint16_t i = 0; i < activeLeds; i++) {
        Serial.printf("%02x%02x%02x ", leds[i].r, leds[i].g, leds[i].b);
      }
      Serial.println();
    } else if (line == "feat") {
      const AudioDsp::Snapshot d = AudioDsp::snapshot();
      Serial.printf("feat level=%.3f db=%.1f rise=%.1f attacks=%u strength=%.2f "
                    "pitch=%d note=%d midi=%.2f cents=%.1f conf=%.2f vel=%.1f cpu=%.1f\n",
                    d.level, d.db, d.rise, (unsigned)d.attacks, d.attackStrength,
                    d.pitchValid, d.note, d.midi, d.cents, d.confidence, d.velocity,
                    d.cpu);
    } else if (line == "adc") {
      printAdc();
    } else if (line == "scope") {
      static uint16_t s[AudioInput::SCOPE_LEN];
      const size_t n = AudioInput::scope(s, AudioInput::SCOPE_LEN);
      for (size_t i = 0; i < n; i++) Serial.printf("%u ", s[i]);
      Serial.println();
    } else if (line.startsWith("pull ")) {
      // Diagnostic with nothing wired to the input: the chip's weak pull-up
      // should read ~3.3 V and pull-down ~0 V. GPIO34 on the DevKit has no pulls.
      const gpio_num_t pin = (gpio_num_t)AudioInput::ADC_GPIO;
      const String mode = line.substring(5);
      esp_err_t r = gpio_pullup_dis(pin);
      if (r == ESP_OK) r = gpio_pulldown_dis(pin);
      if (r == ESP_OK && mode == "up")   r = gpio_pullup_en(pin);
      if (r == ESP_OK && mode == "down") r = gpio_pulldown_en(pin);
      if (r == ESP_OK) Serial.printf("pull %s\n", mode == "up" || mode == "down" ? mode.c_str() : "off");
      else             Serial.println(F("error this pin has no internal pull resistors"));
    } else if (line == "adcrestart") {
      AudioInput::requestRestart();
      Serial.println(F("adc restart requested"));
    } else if (line == "hit" || line.startsWith("hit ")) {
      fakeHitNote    = line.length() > 4 ? constrain((int)line.substring(4).toInt(), 24, 108) : 52;
      fakeHitAt      = millis();
      fakeHitPending = true;
      Serial.printf("hit midi %d\n", fakeHitNote);
    } else if (line == "wdtest") {
      Serial.printf("stalling loop(); the watchdog restarts the chip in %u s\n", (unsigned)WDT_TIMEOUT_S);
      Serial.flush();
      for (;;) delay(1000);   // delay() yields, so only the watchdog notices
    } else if (line.length()) {
      Serial.println(F("commands: {json} | cfg | presets | preset N | leds | feat | adc | scope | pull up|down|off | adcrestart | hit [N] | wdtest"));
    }
    line = "";
  }
}

void setup() {
  // Watchdog period for every task that subscribes (audio task, loop()).
  // The IDF starts it at 5 s with a panic + restart on timeout.
  esp_task_wdt_init(WDT_TIMEOUT_S, true);
  StatusLed::begin();             // XIAO onboard LED blinks until setup() is done
  Serial.setRxBufferSize(1024);   // full settings JSON fits in one line
#if ARDUINO_USB_CDC_ON_BOOT
  // Native USB serial (XIAO): with a host attached but no terminal open the
  // TX queue fills and each print would stall loop() for 100 ms. Drop output
  // instead, and queue enough for the longest reply (scope, cfg).
  Serial.setTxBufferSize(4096);
  Serial.setTxTimeoutMs(0);
#endif
  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println(F("== Guitar RGB : Phase 1 guitar input + web control =="));
  Serial.printf("Chip %s rev %d, %d cores @ %u MHz, heap %u\n",
                ESP.getChipModel(), ESP.getChipRevision(), ESP.getChipCores(),
                ESP.getCpuFreqMHz(), ESP.getFreeHeap());
  Serial.printf("Last reset: %s%s\n", ResetReason::key(),
                ResetReason::abnormal() ? "  <-- crash, watchdog or supply dip" : "");

  FastLED.addLeds<LED_TYPE, LED_DATA_PIN, COLOR_ORDER>(leds, MAX_LED_COUNT)
         .setCorrection(TypicalLEDStrip);
  FastLED.setBrightness(64);
  FastLED.clear(true);

  ConfigStore::begin();
  activeLeds = ConfigStore::snapshot().ledCount;
  engine.begin(leds, activeLeds);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  if (MDNS.begin(MDNS_NAME)) MDNS.addService("http", "tcp", 80);

  webPortalBegin(leds, MAX_LED_COUNT);

  const bool audioOk = AudioInput::begin();
  if (audioOk) {
    Serial.printf("Guitar input: ADC DMA on " AUDIO_INPUT_PIN_LABEL " @ %u Hz\n",
                  (unsigned)AudioInput::SAMPLE_RATE);
  } else {
    Serial.println(F("Guitar input: FAILED to start the ADC on " AUDIO_INPUT_PIN_LABEL));
  }
  Serial.println(F("LED data: " LED_PIN_LABEL));

  Serial.printf("Wi-Fi AP \"%s\"  password \"%s\"\n", AP_SSID, AP_PASS);
  Serial.printf("Open http://%s/  or  http://%s.local/\n",
                WiFi.softAPIP().toString().c_str(), MDNS_NAME);

  // Steady LED = ready; a failed guitar input keeps the boot blink.
  if (audioOk) StatusLed::setReady();

  // From here on a stuck loop() restarts the chip (the core feeds the
  // watchdog before each loop() call).
  enableLoopWDT();
}

void loop() {
  webPortalLoop();
  handleSerial();
  ConfigStore::loop();   // deferred settings save

  const uint32_t now = millis();
  static uint32_t lastFrame = 0;
  static uint32_t lastBeat  = 0;

  if (now - lastFrame >= FRAME_MS) {
    lastFrame = now;
    const Settings s = ConfigStore::snapshot();

    // LED count changed on the web page: blank the whole strip and restart
    // the effects (their state is sized to the old length).
    if (s.ledCount != activeLeds) {
      activeLeds = s.ledCount;
      fill_solid(leds, MAX_LED_COUNT, CRGB::Black);
      engine = EffectEngine();
      engine.begin(leds, activeLeds);
    }

    // Attacks arrive as a counter from the audio task; an attack is "new"
    // for exactly one frame (the refractory period is longer than a frame).
    static uint32_t seenAttacks = 0;
    const AudioDsp::Snapshot d = AudioDsp::snapshot();
    AudioFeatures audio;
    audio.level          = d.level;
    audio.attackDetected = d.attacks != seenAttacks;
    audio.attackStrength = d.attackStrength;
    audio.pitchValid     = d.pitchValid;
    audio.midiNote       = d.midi;
    audio.note           = d.note;
    audio.cents          = d.cents;
    audio.pitchVelocity  = d.velocity;
    seenAttacks = d.attacks;

    if (fakeHitNote >= 0 && now - fakeHitAt < FAKE_HIT_MS) {
      if (fakeHitPending) {
        audio.attackDetected = true;
        audio.attackStrength = 0.9f;
        fakeHitPending = false;
      }
      audio.level         = fmaxf(audio.level, 0.9f * (1.0f - (now - fakeHitAt) / (float)FAKE_HIT_MS));
      audio.pitchValid    = true;
      audio.midiNote      = fakeHitNote;
      audio.note          = fakeHitNote;
      audio.cents         = 0.0f;
      audio.pitchVelocity = 0.0f;
    }

    const bool tunerActive = TunerMode::active();
    if (tunerActive) engine.renderTuner(s, now, audio);
    else             engine.render(s, now, audio);
    fill_solid(leds + activeLeds, MAX_LED_COUNT - activeLeds, CRGB::Black);
    FastLED.setBrightness(tunerActive ? max(s.brightness, (uint8_t)32)
                                      : (s.power ? s.brightness : 0));
    FastLED.show();
  }

  if (now - lastBeat >= HEARTBEAT_MS) {
    lastBeat = now;
    const AudioInput::Stats a = AudioInput::stats();
    Serial.printf("[hb] up=%lus rst=%s clients=%d heap=%u | adc running=%d %.0fHz dc=%.2fV p2p=%.3fV rail=%u oor=%u restarts=%u | dsp %.1f%%\n",
                  now / 1000UL, ResetReason::key(), WiFi.softAPgetStationNum(), ESP.getFreeHeap(),
                  a.running, a.sampleRate, a.dcV, a.p2pV,
                  (unsigned)a.clipped, (unsigned)a.outOfRange, (unsigned)a.restarts, AudioDsp::snapshot().cpu);
  }
}
