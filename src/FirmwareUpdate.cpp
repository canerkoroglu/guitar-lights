#include "FirmwareUpdate.h"
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_task_wdt.h>

// Asks the Arduino core not to confirm a new image at boot: loop() does.
extern "C" bool verifyRollbackLater() { return true; }

namespace {

constexpr size_t  CHIP_ID_OFFSET = 12;   // esp_image_header_t::chip_id, little endian
#if CONFIG_IDF_TARGET_ESP32S3
constexpr uint8_t CHIP_ID = 9;
#else
constexpr uint8_t CHIP_ID = 0;
#endif

const char* err     = "";
bool        running = false;
size_t      total   = 0, written = 0;
int         lastPct = -1;
void (*progressFn)(uint8_t) = nullptr;

bool fail(const char* why) {
  err = why;
  if (running) Update.abort();
  running = false;
  Serial.printf("update: failed, %s\n", why);
  return false;
}

}  // namespace

bool FirmwareUpdate::start(size_t size) {
  if (running) Update.abort();
  running = false;
  err     = "";
  total   = size;
  written = 0;
  lastPct = -1;
  if (!esp_ota_get_next_update_partition(nullptr)) return fail("no_slot");
  if (size < 1024) return fail("not_firmware");
  if (!Update.begin(size)) return fail("too_large");
  running = true;
  Serial.printf("update: receiving %u bytes\n", (unsigned)size);
  return true;
}

bool FirmwareUpdate::write(const uint8_t* data, size_t n) {
  // The whole upload runs inside one loop() pass: keep the watchdog fed as
  // long as data keeps coming, also while a refused upload drains.
  esp_task_wdt_reset();
  if (!running) return false;
  if (written == 0) {
    if (n <= CHIP_ID_OFFSET + 1 || data[0] != 0xE9) return fail("not_firmware");
    if (data[CHIP_ID_OFFSET] != CHIP_ID || data[CHIP_ID_OFFSET + 1] != 0) return fail("wrong_board");
  }
  if (Update.write(const_cast<uint8_t*>(data), n) != n) return fail("write");
  written += n;
  const int pct = (int)(written * 100ULL / total);
  if (progressFn && pct != lastPct) progressFn((uint8_t)pct);
  lastPct = pct;
  return true;
}

bool FirmwareUpdate::finish() {
  if (!running) return false;
  esp_task_wdt_reset();
  if (!Update.end()) return fail("check");   // incomplete, or the image does not verify
  running = false;
  Serial.println(F("update: complete, restarting into the new firmware"));
  return true;
}

void FirmwareUpdate::cancel(const char* why) { fail(why); }

const char* FirmwareUpdate::error() { return err; }

void FirmwareUpdate::onProgress(void (*fn)(uint8_t)) { progressFn = fn; }

bool FirmwareUpdate::onTrial() {
  static bool trial = true;   // once false it stays false: no more flash reads
  if (trial) {
    esp_ota_img_states_t st;
    trial = esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK &&
            st == ESP_OTA_IMG_PENDING_VERIFY;
  }
  return trial;
}

void FirmwareUpdate::loop(bool healthy) {
  static bool     done = false;
  static uint32_t since = 0;
  if (done) return;
  if (!onTrial()) { done = true; return; }
  const uint32_t now = millis();
  if (!healthy || since == 0) { since = now ? now : 1; return; }
  if (now - since < CONFIRM_MS) return;
  if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) Serial.println(F("update: new firmware confirmed"));
  done = true;
}
