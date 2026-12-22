/*
 * WebPortal.h — HTTP server for the LED control UI.
 *
 *   GET  /            -> control page
 *   GET  /api/config  -> current Settings as JSON
 *   POST /api/config  -> merge JSON into Settings, apply live
 *                        (saved to NVS after 2 s of no further changes)
 *   GET  /api/presets -> {"presets":["Classic VU", ...]}
 *   POST /api/preset?i=N -> apply preset N, return the full settings JSON
 *   POST /api/reset   -> restore defaults, save, return them as JSON
 *   GET  /api/leds    -> {"leds":["#rrggbb",...], "level", "db", "rise", "attacks",
 *                         "note" (-1 if none), "cents", "conf"}
 *   GET  /api/adc     -> guitar input stats + latest 512 raw samples
 *   POST /api/hit     -> synthetic pick on a random note in the pitch range (TestHit.h)
 *   GET  /api/system  -> {"reset" (ResetReason.h key), "abnormal", "up" (s),
 *                         "heap", "minHeap" (bytes), "defaultPass"}
 *   POST /api/tuner?on=1|0 -> tuner on the LEDs on/off
 *   POST /api/wifi    -> {"password": "..."}: save a new Wi-Fi password, restart
 */
#pragma once
#include <FastLED.h>

void webPortalBegin(const CRGB* leds, uint16_t numLeds);
void webPortalLoop();   // call every loop(); non-blocking
