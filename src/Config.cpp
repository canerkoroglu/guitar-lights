#include "Config.h"
#include <Preferences.h>
#include <ArduinoJson.h>

static Settings    g;
static Preferences prefs;
static portMUX_TYPE settingsMux = portMUX_INITIALIZER_UNLOCKED;

// Changes apply immediately but are written to flash (NVS) only after
// SAVE_DELAY_MS without further changes. Dragging a slider would otherwise
// hammer the flash with dozens of writes per second.
static constexpr uint32_t SAVE_DELAY_MS = 2000;
static bool     dirty      = false;
static uint32_t lastChange = 0;
static uint32_t rev        = 0;   // only touched from loop()

static String toHex(const RGBColor& c) {
  char b[8];
  snprintf(b, sizeof(b), "#%02x%02x%02x", c.r, c.g, c.b);
  return String(b);
}

static RGBColor fromHex(const char* s) {
  RGBColor c{0, 0, 0};
  if (!s) return c;
  if (*s == '#') s++;
  long v = strtol(s, nullptr, 16);
  c.r = (v >> 16) & 0xFF;
  c.g = (v >> 8) & 0xFF;
  c.b = v & 0xFF;
  return c;
}

void ConfigStore::setDefaults() {
  Settings d{};
  d.ledCount    = MAX_LED_COUNT;
  d.power       = true;
  d.brightness  = 64;
  d.ledMaxMa    = 500;           // leaves room for the ESP32 on a 1 A supply
  d.mode        = MODE_VU;       // audio-reactive default for the guitar input
  d.speed       = 50;
  d.trail       = 50;
  d.staticColor = {255, 0, 0};
  d.pitchLow    = 40;   // E2, lowest open string
  d.pitchHigh   = 76;   // E5 (readme.md Phase 4 target range)
  d.reverse     = false;

  // 12-step hue wheel, C = red ... B = rose (readme.md "Pitch Color" example).
  static const uint32_t pal[12] = {
    0xff0000, 0xff7f00, 0xffff00, 0x7fff00, 0x00ff00, 0x00ff7f,
    0x00ffff, 0x007fff, 0x0000ff, 0x7f00ff, 0xff00ff, 0xff007f
  };
  for (int i = 0; i < 12; i++) {
    d.noteColors[i] = {(uint8_t)(pal[i] >> 16), (uint8_t)(pal[i] >> 8), (uint8_t)pal[i]};
  }

  d.autoGate    = true;
  d.gateDb      = -45;
  d.fullDb      = -6;
  d.releaseMs   = 120;
  d.attackDb    = 6;
  d.pitchConf   = 85;

  d.idleSec     = 0;
  d.idleMode    = MODE_AURORA;
  d.wifiOffMin  = 0;

  portENTER_CRITICAL(&settingsMux);
  g = d;
  portEXIT_CRITICAL(&settingsMux);
  rev++;
}

uint32_t ConfigStore::revision() { return rev; }

Settings ConfigStore::snapshot() {
  portENTER_CRITICAL(&settingsMux);
  const Settings copy = g;
  portEXIT_CRITICAL(&settingsMux);
  return copy;
}

void ConfigStore::begin() {
  setDefaults();
  prefs.begin("guitarrgb", false);
  String s = prefs.getString("cfg", "");
  if (s.length()) {
    String err;
    fromJson(s, err);   // merge saved values over defaults
  }
}

void ConfigStore::save() {
  prefs.putString("cfg", toJson());
  dirty = false;
}

void ConfigStore::requestSave() {
  dirty      = true;
  lastChange = millis();
}

void ConfigStore::loop() {
  if (dirty && millis() - lastChange >= SAVE_DELAY_MS) save();
}

String ConfigStore::toJson() {
  const Settings s = snapshot();
  JsonDocument doc;
  doc["ledCount"]    = s.ledCount;
  doc["power"]       = s.power;
  doc["brightness"]  = s.brightness;
  doc["ledMaxMa"]    = s.ledMaxMa;
  doc["mode"]        = s.mode;
  doc["speed"]       = s.speed;
  doc["trail"]       = s.trail;
  doc["staticColor"] = toHex(s.staticColor);
  doc["pitchLow"]    = s.pitchLow;
  doc["pitchHigh"]   = s.pitchHigh;
  doc["reverse"]     = s.reverse;

  JsonArray nc = doc["noteColors"].to<JsonArray>();
  for (int i = 0; i < 12; i++) nc.add(toHex(s.noteColors[i]));

  doc["autoGate"]  = s.autoGate;
  doc["gateDb"]    = s.gateDb;
  doc["fullDb"]    = s.fullDb;
  doc["releaseMs"] = s.releaseMs;
  doc["attackDb"]  = s.attackDb;
  doc["pitchConf"] = s.pitchConf;

  doc["idleSec"]    = s.idleSec;
  doc["idleMode"]   = s.idleMode;
  doc["wifiOffMin"] = s.wifiOffMin;

  String out;
  serializeJson(doc, out);
  return out;
}

bool ConfigStore::fromJson(const String& body, String& err) {
  JsonDocument doc;
  DeserializationError e = deserializeJson(doc, body);
  if (e) { err = e.c_str(); return false; }
  if (!doc.is<JsonObject>()) { err = "expected JSON object"; return false; }
  Settings next = snapshot();

  // Partial updates are allowed: only keys present in the body change.
  if (!doc["ledCount"].isNull())    next.ledCount   = constrain(doc["ledCount"].as<int>(), 1, (int)MAX_LED_COUNT);
  if (!doc["power"].isNull())       next.power      = doc["power"].as<bool>();
  if (!doc["brightness"].isNull())  next.brightness = constrain(doc["brightness"].as<int>(), 0, 255);
  if (!doc["ledMaxMa"].isNull())    next.ledMaxMa   = constrain(doc["ledMaxMa"].as<int>(), (int)LED_MA_MIN, (int)LED_MA_MAX);
  if (!doc["mode"].isNull())        next.mode       = constrain(doc["mode"].as<int>(), 0, (int)MODE_COUNT - 1);
  if (!doc["speed"].isNull())       next.speed      = constrain(doc["speed"].as<int>(), 1, 100);
  if (!doc["trail"].isNull())       next.trail      = constrain(doc["trail"].as<int>(), 1, 100);
  if (!doc["staticColor"].isNull()) next.staticColor = fromHex(doc["staticColor"].as<const char*>());
  if (!doc["pitchLow"].isNull())    next.pitchLow   = constrain(doc["pitchLow"].as<int>(), 24, 107);
  if (!doc["pitchHigh"].isNull())   next.pitchHigh  = constrain(doc["pitchHigh"].as<int>(), 25, 108);
  if (!doc["reverse"].isNull())     next.reverse    = doc["reverse"].as<bool>();
  if (next.pitchHigh <= next.pitchLow)    next.pitchHigh  = next.pitchLow + 1;

  if (doc["noteColors"].is<JsonArray>()) {
    int i = 0;
    for (JsonVariant v : doc["noteColors"].as<JsonArray>()) {
      if (i >= 12) break;
      next.noteColors[i++] = fromHex(v.as<const char*>());
    }
  }

  if (!doc["autoGate"].isNull())  next.autoGate    = doc["autoGate"].as<bool>();
  if (!doc["gateDb"].isNull())    next.gateDb      = constrain(doc["gateDb"].as<int>(), -80, -10);
  if (!doc["fullDb"].isNull())    next.fullDb      = constrain(doc["fullDb"].as<int>(), -40, 0);
  if (!doc["releaseMs"].isNull()) next.releaseMs   = constrain(doc["releaseMs"].as<int>(), 20, 1000);
  if (!doc["attackDb"].isNull())  next.attackDb    = constrain(doc["attackDb"].as<int>(), 2, 30);
  if (!doc["pitchConf"].isNull()) next.pitchConf   = constrain(doc["pitchConf"].as<int>(), 50, 99);
  if (!doc["idleSec"].isNull())    next.idleSec    = constrain(doc["idleSec"].as<int>(), 0, 3600);
  if (!doc["idleMode"].isNull()) {
    const int m = doc["idleMode"].as<int>();
    if (m >= 0 && m < MODE_COUNT && isAmbient(m)) next.idleMode = m;
  }
  if (!doc["wifiOffMin"].isNull()) next.wifiOffMin = constrain(doc["wifiOffMin"].as<int>(), 0, 120);
  if (next.fullDb < next.gateDb + 6)    next.fullDb      = next.gateDb + 6;   // keep a usable range

  portENTER_CRITICAL(&settingsMux);
  g = next;
  portEXIT_CRITICAL(&settingsMux);
  rev++;
  return true;
}
