/*
 * ResetReason.h — why the chip last restarted, for the serial log and the
 * web page (GET /api/system).
 *
 * "Abnormal" restarts are the ones to look into: a crash (panic), a watchdog
 * (task_wdt: loop() or the audio task stopped running), or a supply dip
 * (brownout: often the LED supply sagging at high brightness).
 */
#pragma once
#include <esp_system.h>
#include <esp_rom_sys.h>
#if CONFIG_IDF_TARGET_ESP32S3
#include <soc/reset_reasons.h>
#endif

namespace ResetReason {

inline const char* key() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "poweron";
    case ESP_RST_EXT:       return "ext";
    case ESP_RST_SW:        return "sw";
    case ESP_RST_PANIC:     return "panic";
    case ESP_RST_INT_WDT:   return "int_wdt";
    case ESP_RST_TASK_WDT:  return "task_wdt";
    case ESP_RST_WDT:       return "wdt";
    case ESP_RST_DEEPSLEEP: return "deepsleep";
    case ESP_RST_BROWNOUT:  return "brownout";
    case ESP_RST_SDIO:      return "sdio";
    default:                break;
  }
#if CONFIG_IDF_TARGET_ESP32S3
  // IDF 4.4 reports a reset from the native USB port (esptool after an
  // upload) as unknown; the ROM's own reset reason names it.
  const soc_reset_reason_t raw = esp_rom_get_reset_reason(0);
  if (raw == RESET_REASON_CORE_USB_UART || raw == RESET_REASON_CORE_USB_JTAG) return "usb";
#endif
  return "unknown";
}

inline bool abnormal() {
  const esp_reset_reason_t r = esp_reset_reason();
  return r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT ||
         r == ESP_RST_WDT || r == ESP_RST_BROWNOUT;
}

}  // namespace ResetReason
