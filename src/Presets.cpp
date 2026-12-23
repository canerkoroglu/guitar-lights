#include "Presets.h"
#include <ArduinoJson.h>
#include <Preferences.h>
#include <initializer_list>
#include "Config.h"
#include "PresetCycle.h"

// Note color sets, C to B.
#define RAINBOW R"(["#ff0000","#ff7f00","#ffff00","#7fff00","#00ff00","#00ff7f","#00ffff","#007fff","#0000ff","#7f00ff","#ff00ff","#ff007f"])"
#define FIRE    R"(["#ff0000","#ff2200","#ff4800","#ff6a00","#ff8c00","#ffb200","#ffd400","#ffb200","#ff8c00","#ff6a00","#ff4800","#ff2200"])"
#define ICE     R"(["#00ffff","#00d4ff","#00aaff","#007fff","#0055ff","#002aff","#0000ff","#002aff","#0055ff","#007fff","#00aaff","#00d4ff"])"
#define NEON    R"(["#ff00ff","#00ffff","#aaff00","#ff0080","#00ff80","#ffff00","#8000ff","#00aaff","#ff5500","#ff00aa","#00ff00","#0055ff"])"
#define SUNSET  R"(["#ff0000","#ff3300","#ff6600","#ff9900","#ff6633","#ff3366","#ff0066","#cc0099","#9900cc","#cc0099","#ff0066","#ff3333"])"

namespace {

struct Preset {
  const char* name;
  const char* json;   // only effect, speed, trail, static color, note colors
};

// Effect numbers are EffectMode values (Config.h).
const Preset PRESETS[] = {
  {"Classic VU",    R"({"mode":3,"speed":50,"trail":50,"noteColors":)" RAINBOW "}"},
  {"Rainbow notes", R"({"mode":4,"speed":50,"trail":50,"noteColors":)" RAINBOW "}"},
  {"Melody trail",  R"({"mode":5,"speed":50,"trail":85,"noteColors":)" RAINBOW "}"},
  {"Slide",         R"({"mode":6,"speed":60,"trail":40,"noteColors":)" NEON "}"},
  {"Blues",         R"({"mode":7,"speed":30,"trail":80,"noteColors":)" ICE "}"},
  {"Stage",         R"({"mode":8,"speed":75,"trail":30,"noteColors":)" NEON "}"},
  {"Metal",         R"({"mode":8,"speed":95,"trail":15,"noteColors":)" FIRE "}"},
  {"Chill",         R"({"mode":2,"speed":15,"trail":50,"staticColor":"#ff8c1a"})"},
  {"Party",         R"({"mode":1,"speed":80,"trail":50})"},
  {"Campfire",      R"({"mode":16,"speed":50,"trail":70})"},
  {"Night ocean",   R"({"mode":11,"speed":20,"trail":50})"},
  {"Strobe",        R"({"mode":13,"speed":50,"trail":50,"noteColors":)" NEON "}"},
  {"Sparks",        R"({"mode":17,"speed":50,"trail":40,"noteColors":)" NEON "}"},
  {"Rhythm",        R"({"mode":19,"speed":50,"trail":50,"noteColors":)" NEON "}"},
  {"Starry night",  R"({"mode":9,"speed":30,"trail":80,"staticColor":"#b0c8ff"})"},
  {"Police",        R"({"mode":20,"speed":60,"trail":50})"},
  {"Northern lights", R"({"mode":21,"speed":25,"trail":50})"},
  {"Heartbeat",     R"({"mode":22,"speed":35,"trail":50,"staticColor":"#ff1030","noteColors":)" FIRE "}"},
  {"Peak meter",    R"({"mode":23,"speed":40,"trail":50,"staticColor":"#00ff60","noteColors":)" RAINBOW "}"},
  {"Explosion",     R"({"mode":24,"speed":80,"trail":40,"noteColors":)" NEON "}"},
  {"Rain",          R"({"mode":25,"speed":45,"trail":70,"noteColors":)" ICE "}"},
  {"Ice comet",     R"({"mode":18,"speed":70,"trail":65,"noteColors":)" ICE "}"},
  {"Sunset",        R"({"mode":7,"speed":25,"trail":85,"noteColors":)" SUNSET "}"},
  {"Lava lamp",     R"({"mode":12,"speed":12,"trail":50})"},
  {"Spectrum",      R"({"mode":26,"speed":50,"trail":45})"},
  {"Tone color",    R"({"mode":27,"speed":50,"trail":50})"},
  {"On the beat",   R"({"mode":28,"speed":50,"trail":45,"staticColor":"#ff40a0","noteColors":)" NEON "}"},
  {"Color wipe",    R"({"mode":29,"speed":40,"trail":50,"noteColors":)" RAINBOW "}"},
  {"Theater lights", R"({"mode":30,"speed":45,"trail":50,"staticColor":"#ffb040"})"},
  {"Bouncing balls", R"({"mode":31,"speed":50,"trail":30,"noteColors":)" NEON "}"},
  {"Meteor",        R"({"mode":32,"speed":55,"trail":70,"noteColors":)" FIRE "}"},
  {"Juggle",        R"({"mode":33,"speed":45,"trail":55,"noteColors":)" RAINBOW "}"},
  {"Plasma",        R"({"mode":34,"speed":35,"trail":50})"},
  {"Confetti",      R"({"mode":35,"speed":60,"trail":70,"noteColors":)" NEON "}"},
  {"Candle",        R"({"mode":36,"speed":50,"trail":50,"staticColor":"#ff7a18"})"},
  {"Firework show", R"({"mode":37,"speed":50,"trail":55,"noteColors":)" NEON "}"},
  {"Fireworks",     R"({"mode":38,"speed":60,"trail":55,"noteColors":)" NEON "}"},
  {"Thunder",       R"({"mode":39,"speed":50,"trail":50,"staticColor":"#5080ff","noteColors":)" ICE "}"},
  {"Paint",         R"({"mode":40,"speed":60,"trail":80,"noteColors":)" RAINBOW "}"},
  {"Sound wave",    R"({"mode":41,"speed":55,"trail":50,"staticColor":"#00c8ff","noteColors":)" RAINBOW "}"},
  {"Loud rainbow",  R"({"mode":42,"speed":50,"trail":50})"},
};

constexpr int COUNT = sizeof(PRESETS) / sizeof(PRESETS[0]);
static_assert(COUNT <= 64 && COUNT <= Presets::USER_BASE, "favorites are a 64-bit mask");

constexpr const char* NVS_SPACE = "guitarpre";

struct UserPreset { String name, look; };   // look: same JSON as above; empty = free slot
UserPreset users[Presets::USER_SLOTS];
uint64_t   favBuiltIn = 0;                  // bit = preset id
uint8_t    favUser    = 0;                  // bit = slot
int        lastApplied = -1;

int  slotOf(int id) { return id - Presets::USER_BASE; }
bool isUser(int id) {
  return id >= Presets::USER_BASE && slotOf(id) < Presets::USER_SLOTS && users[slotOf(id)].look.length();
}
bool exists(int id) { return (id >= 0 && id < COUNT) || isUser(id); }

const char* slotKey(int slot) {
  static char k[4];
  snprintf(k, sizeof(k), "u%d", slot);
  return k;
}

bool saveFavorites() {
  Preferences p;
  if (!p.begin(NVS_SPACE, false)) return false;
  const bool ok = p.putULong64("favB", favBuiltIn) && p.putUChar("favU", favUser);
  p.end();
  return ok;
}

bool validName(const String& n) {
  if (!n.length() || n.length() > Presets::NAME_MAX_BYTES) return false;
  for (size_t i = 0; i < n.length(); i++) {
    if ((uint8_t)n[i] < 0x20 || n[i] == 0x7f) return false;
  }
  return true;
}

// The part of the settings a preset covers.
String currentLook() {
  JsonDocument all, look;
  deserializeJson(all, ConfigStore::toJson());
  for (const char* k : {"mode", "speed", "trail", "staticColor", "noteColors"}) look[k] = all[k];
  String out;
  serializeJson(look, out);
  return out;
}

}  // namespace

void Presets::begin() {
  Preferences p;
  if (!p.begin(NVS_SPACE, false)) return;
  favBuiltIn = p.getULong64("favB", 0);
  favUser    = p.getUChar("favU", 0);
  for (int i = 0; i < USER_SLOTS; i++) {
    if (!p.isKey(slotKey(i))) continue;
    JsonDocument doc;
    if (deserializeJson(doc, p.getString(slotKey(i)))) continue;
    users[i].name = doc["name"].as<String>();
    serializeJson(doc["look"], users[i].look);
  }
  p.end();
}

int Presets::builtInCount() { return COUNT; }

String Presets::name(int id) {
  if (id >= 0 && id < COUNT) return PRESETS[id].name;
  return isUser(id) ? users[slotOf(id)].name : String();
}

String Presets::look(int id) {
  if (id >= 0 && id < COUNT) return PRESETS[id].json;
  return isUser(id) ? users[slotOf(id)].look : String();
}

bool Presets::apply(int id) {
  if (!exists(id)) return false;
  String err;
  if (!ConfigStore::fromJson(look(id), err)) return false;
  ConfigStore::requestSave();
  lastApplied = id;
  return true;
}

int Presets::current() { return lastApplied; }

int Presets::next() {
  int    ids[COUNT + USER_SLOTS];
  size_t n = 0;
  for (int pass = 0; pass < 2 && n == 0; pass++) {   // favorites, or all if there are none
    for (int id = 0; id < COUNT; id++) if (pass || isFavorite(id)) ids[n++] = id;
    for (int i = 0; i < USER_SLOTS; i++) {
      const int id = USER_BASE + i;
      if (isUser(id) && (pass || isFavorite(id))) ids[n++] = id;
    }
  }
  return nextPreset(ids, n, lastApplied);
}

bool Presets::isFavorite(int id) {
  if (id >= 0 && id < COUNT) return favBuiltIn >> id & 1;
  return isUser(id) && (favUser >> slotOf(id) & 1);
}

bool Presets::setFavorite(int id, bool on) {
  if (!exists(id)) return false;
  if (isUser(id)) favUser    = on ? favUser | 1u << slotOf(id) : favUser & ~(1u << slotOf(id));
  else            favBuiltIn = on ? favBuiltIn | 1ull << id : favBuiltIn & ~(1ull << id);
  return saveFavorites();
}

int Presets::saveCurrent(const String& wanted, const char*& err) {
  String name = wanted;
  name.trim();
  if (!validName(name)) { err = "name"; return -1; }
  int slot = -1;
  for (int i = USER_SLOTS - 1; i >= 0; i--) if (!users[i].look.length()) slot = i;
  for (int i = 0; i < USER_SLOTS; i++) if (users[i].look.length() && users[i].name == name) slot = i;   // replace
  if (slot < 0) { err = "full"; return -1; }

  const String look = currentLook();
  JsonDocument doc;
  doc["name"] = name;
  doc["look"] = serialized(look);
  String body;
  serializeJson(doc, body);
  Preferences p;
  bool ok = p.begin(NVS_SPACE, false);
  if (ok) {
    ok = p.putString(slotKey(slot), body) == body.length();
    p.end();
  }
  if (!ok) { err = "flash"; return -1; }
  users[slot]  = {name, look};
  lastApplied  = USER_BASE + slot;
  return lastApplied;
}

bool Presets::remove(int id) {
  if (!isUser(id)) return false;
  Preferences p;
  if (!p.begin(NVS_SPACE, false)) return false;
  const bool ok = p.remove(slotKey(slotOf(id)));
  p.end();
  if (!ok) return false;
  if (isFavorite(id)) setFavorite(id, false);
  users[slotOf(id)] = {};
  if (lastApplied == id) lastApplied = -1;
  return true;
}
