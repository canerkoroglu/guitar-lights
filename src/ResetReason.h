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

namespace ResetReason {

inline const char* key(esp_reset_reason_t r = esp_reset_reason()) {
  switch (r) {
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
    default:                return "unknown";
  }
}

inline bool abnormal(esp_reset_reason_t r = esp_reset_reason()) {
  return r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT ||
         r == ESP_RST_WDT || r == ESP_RST_BROWNOUT;
}

}  // namespace ResetReason
