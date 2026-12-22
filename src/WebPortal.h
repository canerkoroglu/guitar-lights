/*
 * WebPortal.h — HTTP server for the LED control UI.
 *
 *   GET  /            -> control page
 *   GET  /api/config  -> current Settings as JSON
 *   POST /api/config  -> merge JSON into Settings, apply live
 *                        (saved to NVS after 2 s of no further changes)
 *   GET  /api/presets -> {"presets":["Classic VU", ...], "user":[{"id","name"}, ...],
 *                         "fav":[ids], "slots"}
 *   POST /api/preset?i=ID -> apply a preset, return the full settings JSON
 *   POST /api/preset/save    -> {"name"}: save the current look as an own preset
 *   POST /api/preset/delete?i=ID    POST /api/preset/fav?i=ID&on=1|0
 *                         (these three return the same list as GET /api/presets)
 *   POST /api/reset   -> restore defaults, save, return them as JSON
 *   GET  /api/leds    -> {"leds":["#rrggbb",...], "level", "db", "rise", "attacks",
 *                         "note" (-1 if none), "cents", "conf",
 *                         "tuner", "bands":[low,mid,high], "bpm" (0 if none)}
 *   GET  /api/adc     -> guitar input stats + latest 512 raw samples
 *   POST /api/hit     -> synthetic pick on a random note in the pitch range (TestHit.h)
 *   GET  /api/system  -> {"reset" (ResetReason.h key), "abnormal", "up" (s),
 *                         "heap", "minHeap" (bytes), "defaultPass", "version",
 *                         "trial" (new firmware not confirmed yet)}
 *   POST /api/tuner?on=1|0 -> tuner on the LEDs on/off
 *   POST /api/wifi    -> {"password": "..."}: save a new Wi-Fi password, restart
 *   POST /api/update?size=N -> multipart firmware.bin (FirmwareUpdate.h), needs the
 *                         header X-Guitar and a changed Wi-Fi password
 */
#pragma once
#include <FastLED.h>

class TempoTracker;

void webPortalBegin(const CRGB* leds, uint16_t numLeds, const TempoTracker& tempo);
void webPortalLoop();   // call every loop(); non-blocking
