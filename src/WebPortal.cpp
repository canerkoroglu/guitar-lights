#include "WebPortal.h"
#include <WebServer.h>
#include <ArduinoJson.h>
#include "Config.h"
#include "AudioDsp.h"
#include "AudioInput.h"
#include "Presets.h"
#include "TunerMode.h"
#include "ResetReason.h"
#include "TestHit.h"
#include "WifiAp.h"
#include "Restart.h"
#include "FirmwareUpdate.h"
#include "TempoTracker.h"
#include "FwVersion.h"

static WebServer   server(80);
static const CRGB* ledBuf   = nullptr;
static uint16_t    ledCount = 0;
static const TempoTracker* tempo = nullptr;

struct NoiseCalibration {
  bool active = false;
  bool done = false;
  bool failed = false;
  uint8_t windows = 0;
  uint32_t startedAt = 0;
  uint32_t lastWindow = 0;
  float noiseDb = -100.0f;
  int8_t gateDb = -45;
};
static NoiseCalibration noiseCalibration;

static const char INDEX_HTML[] PROGMEM = R"rawhtml(<!doctype html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#0e0f13">
<title>Guitar RGB</title>
<style>
:root{color-scheme:dark;--bg:#0e0f13;--card:#1a1d24;--in:#11141b;--line:#2f3542;--fg:#eceef3;--mut:#9aa1b1;--acc:#5b8cff;--btn:#3a6ae0;--warn:#ffc65c}
*{box-sizing:border-box}
[hidden]{display:none!important}
body{margin:0 auto;max-width:560px;background:var(--bg);color:var(--fg);font:16px/1.4 system-ui,-apple-system,sans-serif;padding:0 16px calc(84px + env(safe-area-inset-bottom))}
h1,h2,h3,p{margin:0}
h1{font-size:22px;line-height:1.2;overflow-wrap:anywhere}
h2{font-size:13px;font-weight:600;color:var(--mut);margin:18px 0 8px}
p.hint{font-size:13px;color:var(--mut);margin:0 0 12px}
:focus-visible{outline:2px solid var(--acc);outline-offset:2px}

header{position:sticky;top:0;z-index:2;background:var(--bg);margin:0 -16px;padding:calc(8px + env(safe-area-inset-top)) 16px 10px;border-bottom:1px solid var(--line)}
.bar{display:flex;align-items:center;gap:8px;min-height:44px}
.bar b{font-size:16px}
.bar label{margin-left:auto}
.link{width:8px;height:8px;border-radius:50%;background:var(--mut)}
.link.ok{background:#3ddc84}.link.bad{background:#ff5d6c}
.strip{display:flex;gap:4px;justify-content:space-between}
.strip i{flex:1;max-width:24px;aspect-ratio:1;border-radius:50%;background:#000;border:1px solid var(--line)}
.note{display:flex;align-items:center;justify-content:space-between;gap:12px;background:#2a2412;color:var(--warn);border-radius:10px;padding:10px 14px;margin-top:12px;font-size:14px}
.note button{flex:none;min-height:36px;padding:0 14px}

.card{background:var(--card);border-radius:14px;padding:14px 16px;margin-top:14px}
.now{display:flex;gap:8px;align-items:flex-start}
.now>div{flex:1;min-width:0}
.now p{font-size:14px;color:var(--mut);margin-top:4px}
.tag{color:var(--warn);font-size:13px;font-weight:400;white-space:nowrap}
.f{padding:8px 0}
.f>div:not([class]){display:flex;justify-content:space-between;gap:12px}
.f>div>span:nth-child(2){color:var(--mut);font-variant-numeric:tabular-nums}
.f p.hint{margin:0}
.row{display:flex;align-items:center;justify-content:space-between;gap:12px;min-height:48px}
.row>b,.row>span:last-child{text-align:right}
input[type=range]{display:block;width:100%;height:36px;margin:0;accent-color:var(--acc)}
select,input[type=text]{font:inherit;min-height:44px;background:var(--in);color:var(--fg);border:1px solid var(--line);border-radius:10px;padding:8px 10px;min-width:0;max-width:100%}
input[type=text]{flex:1;width:100%}
input[type=file]{flex:1;min-width:0;font-size:14px;color:var(--mut)}
input[type=color]{width:56px;height:40px;border:1px solid var(--line);border-radius:10px;background:none;padding:3px}
button{font:inherit;font-weight:500;min-height:44px;border:1px solid var(--line);border-radius:10px;padding:0 16px;cursor:pointer;background:transparent;color:var(--fg)}
button.main{background:var(--btn);border-color:var(--btn);color:#fff}
button.red{color:#ff8a95}
button:disabled{opacity:.4;cursor:default}
.btns{display:flex;gap:10px;margin-top:8px}
.btns button{flex:1}
.icon{flex:none;width:44px;padding:0;font-size:22px;line-height:1;border:0;margin:-8px -8px 0 0;color:var(--mut)}
.icon[aria-pressed=true]{color:#ffd34d}
#tweakBox{border-top:1px solid var(--line);margin-top:14px;padding-top:6px}
.sw{position:relative;display:block;width:52px;height:44px;flex:none;cursor:pointer}
.sw input{position:absolute;opacity:0;inset:0;width:100%;height:100%;margin:0;cursor:pointer}
.sw i{position:absolute;left:0;right:0;top:7px;height:30px;background:#3a4150;border-radius:15px;transition:.2s;pointer-events:none}
.sw i:before{content:"";position:absolute;width:24px;height:24px;left:3px;top:3px;background:#fff;border-radius:50%;transition:.2s}
.sw input:checked+i{background:var(--acc)}
.sw input:checked+i:before{transform:translateX(22px)}
.sw input:focus-visible+i{outline:2px solid var(--acc);outline-offset:2px}

.pals{display:grid;grid-template-columns:repeat(5,1fr);gap:8px;margin-top:6px}
.pals button{padding:0;font-size:12px;overflow:hidden;min-height:56px;display:flex;flex-direction:column;align-items:stretch}
.pals i,.look i{display:block}
.pals i{height:26px;margin-bottom:6px}
.pals .on,.look.on{border-color:var(--acc);box-shadow:0 0 0 1px var(--acc)}
.notes{display:grid;grid-template-columns:repeat(6,1fr);gap:8px;padding:4px 0 10px}
.notes label{display:flex;flex-direction:column;align-items:center;gap:2px;font-size:12px;color:var(--mut)}
.notes input{width:100%}

.seg{display:flex;gap:4px;background:var(--card);border-radius:12px;padding:4px;margin-top:14px}
.seg button{flex:1;border:0;min-height:40px;padding:0 6px;font-size:15px;color:var(--mut)}
.seg button[aria-pressed=true]{background:#343b4b;color:var(--fg)}
.looks{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}
.look{padding:0;min-height:62px;background:var(--card);font-size:14px;line-height:1.2;overflow:hidden;display:flex;flex-direction:column}
.look i{height:8px;width:100%}
.look span{flex:1;display:flex;align-items:center;justify-content:center;padding:6px;width:100%;overflow-wrap:anywhere}
.look .fav::after{content:"\2605";color:#ffd34d;margin-left:4px;font-size:12px}
.empty{color:var(--mut);font-size:14px}

.tuner{display:flex;flex-direction:column;align-items:center;padding:28px 20px 26px}
.tnote{font-size:88px;font-weight:700;line-height:1.1}
.tnote.in,.tcents.in{color:#3ddc84}
.tcents{font-size:18px;color:var(--mut);min-height:1.5em}
.tscale{position:relative;width:100%;height:20px;margin-top:20px;border-radius:10px;background:linear-gradient(90deg,#7a2530,#8a6a1a 35%,#1f7a45 47%,#1f7a45 53%,#8a6a1a 65%,#7a2530)}
.tscale b{position:absolute;top:-5px;width:6px;height:30px;margin-left:-3px;border-radius:3px;background:#fff;left:50%;transition:left .12s}

details>summary{display:flex;align-items:center;gap:10px;min-height:52px;cursor:pointer;list-style:none}
details>summary::-webkit-details-marker{display:none}
details>summary::after{content:"";width:8px;height:8px;border:solid var(--mut);border-width:0 2px 2px 0;transform:rotate(-45deg);flex:none;margin-right:4px;transition:transform .15s}
details[open]>summary::after{transform:rotate(45deg)}
summary small{margin-left:auto;color:var(--mut);font-size:14px;text-align:right}
summary small.warn{color:var(--warn)}
details.in>summary{color:var(--acc);font-size:15px;min-height:44px}
details.in>summary::after{margin-left:auto}
.set{padding:0 16px}
.set>*+*{border-top:1px solid var(--line)}
.set>.row{min-height:60px}
.set details[open]{padding-bottom:12px}
.set details.in{border-top:1px solid var(--line);margin-top:6px}
.set details.in[open]{padding-bottom:0}

canvas{display:block;width:100%;height:120px;background:#0b0c10;border-radius:8px;margin:6px 0}
.chip{font-size:13px;padding:3px 10px;border-radius:999px;background:var(--line)}
.chip.ok{background:#1f5f3a}.chip.bad{background:#7a2530}.chip.info{background:#2c3f7a}
.meter{flex:1;position:relative;height:14px;background:#0b0c10;border-radius:7px;overflow:hidden}
.meter i{position:absolute;left:0;top:0;bottom:0;width:0;background:linear-gradient(90deg,#1f9d55,#e3b341 70%,#d1453b);transition:width .1s}
.dot{width:14px;height:14px;border-radius:50%;background:var(--line);flex:none;transition:background .15s}
.dot.on{background:#fff;box-shadow:0 0 10px #fff}
.bands{flex:1;max-width:60%;display:flex;gap:6px}
#b0{background:#ff5030}#b1{background:#2fd05a}#b2{background:#4a7dff}

nav{position:fixed;left:0;right:0;bottom:0;z-index:2;background:#14171d;border-top:1px solid var(--line);padding-bottom:env(safe-area-inset-bottom)}
nav div{display:flex;max-width:560px;margin:0 auto}
nav button{flex:1;position:relative;border:0;border-radius:0;min-height:60px;font-size:13px;color:var(--mut);display:flex;flex-direction:column;align-items:center;justify-content:center;gap:3px}
nav button[aria-current=page]{color:var(--acc)}
nav button:focus-visible{outline-offset:-3px}
nav svg{width:24px;height:24px;fill:none;stroke:currentColor;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}
nav .badge::before{content:"";position:absolute;top:8px;left:calc(50% + 12px);width:9px;height:9px;border-radius:50%;background:#ff5d6c}
#toast{position:fixed;left:16px;right:16px;bottom:calc(76px + env(safe-area-inset-bottom));z-index:3;max-width:420px;margin:0 auto;background:#343b4b;border-radius:12px;padding:12px 16px;text-align:center;font-size:15px;opacity:0;pointer-events:none;transition:opacity .2s}
#toast.on{opacity:1}
@media (prefers-reduced-motion:reduce){*{transition:none!important}}
</style></head><body>

<header>
  <div class="bar"><b>Guitar RGB</b><i class="link" id="link" role="img"></i>
    <label class="sw"><input type="checkbox" id="power" data-aria="power" checked><i></i></label></div>
  <div class="strip" id="strip" aria-hidden="true"></div>
</header>
<div class="note" id="offline" role="status" hidden><span data-t="offline"></span></div>
<div class="note" id="tunerNote" hidden><span data-t="tunerIsOn"></span><button id="tunerOff" data-t="turnOff"></button></div>

<main id="p-lights">
  <div class="card">
    <div class="now"><div><h1><span id="nowName">&ndash;</span> <span class="tag" id="nowTag" data-t="changed" hidden></span></h1><p id="nowDesc"></p></div>
      <button class="icon" id="star" aria-pressed="false" hidden>&#9734;</button></div>
    <div class="f" style="margin-top:8px"><div><label for="brightness" data-t="brightness"></label><span id="brightnessV"></span></div><input type="range" id="brightness" min="0" max="255" data-k></div>
    <div class="btns"><button id="tweak" aria-expanded="false" aria-controls="tweakBox" data-t="tweak"></button><button id="hit" data-t="testPick"></button></div>
    <div id="tweakBox" hidden>
      <div class="row"><label for="mode" data-t="effect"></label><select id="mode" data-k></select></div>
      <div class="f" data-use="s"><div><label for="speed" data-t="speed"></label><span id="speedV"></span></div><input type="range" id="speed" min="1" max="100" data-k></div>
      <div class="f" data-use="t"><div><label for="trail" data-t="trail"></label><span id="trailV"></span></div><input type="range" id="trail" min="1" max="100" data-k></div>
      <div class="row" data-use="c"><label for="staticColor" id="colorLabel"></label><input type="color" id="staticColor" data-k></div>
      <div class="f" data-use="n"><div><span data-t="noteColors"></span></div><div class="pals" id="pals"></div>
        <details class="in"><summary data-t="eachNote"></summary><div class="notes" id="notes"></div></details></div>
      <div class="f"><div><label for="ownName" data-t="saveOwn"></label></div>
        <div class="row"><input type="text" id="ownName" maxlength="24" autocomplete="off"><button class="main" id="ownSave" data-t="save"></button></div></div>
      <div class="btns"><button id="undo" data-t="undo" hidden></button><button class="red" id="ownDel" data-t="deleteOwn" hidden></button></div>
    </div>
  </div>
  <div class="seg" id="seg" role="group" data-aria="looks"><button data-g="play" data-t="gPlay"></button><button data-g="amb" data-t="gAmbient"></button><button data-g="mine" data-t="gMine"></button></div>
  <div id="looks"></div>
</main>

<main id="p-tuner" hidden>
  <div class="card tuner">
    <div class="tnote" id="tNote">&ndash;</div>
    <div class="tcents" id="tCents"></div>
    <div class="tscale"><b id="tNeedle" hidden></b></div>
  </div>
  <p class="hint" style="margin-top:14px" data-t="tunerHint"></p>
</main>

<main id="p-settings" hidden>
  <div class="card set">
    <details id="guitarSet"><summary><span data-t="guitar"></span><small id="guitarV"></small></summary>
      <div class="row"><span data-t="level"></span><div class="meter"><i id="meter"></i></div><b class="dot" id="attackDot"></b></div>
      <p class="hint" data-t="levelHint"></p>
      <div class="f"><div><label for="sens" data-t="sens"></label><span id="sensV"></span></div><input type="range" id="sens" min="0" max="40"></div>
      <details class="in"><summary data-t="fine"></summary>
        <div class="row"><label for="autoGate" data-t="autoGate"></label><label class="sw"><input type="checkbox" id="autoGate" data-k><i></i></label></div>
        <p class="hint" data-t="autoGateHint"></p>
        <div id="manualGate"><div class="f"><div><label for="gateDb" data-t="gate"></label><span id="gateDbV"></span></div><input type="range" id="gateDb" min="-80" max="-10" data-k></div>
          <div class="row"><span data-t="calibrateHint"></span><button id="calibrate" data-t="calibrate"></button></div>
          <p class="hint" id="calStatus" role="status"></p></div>
        <div class="f"><div><label for="attackDb" data-t="attack"></label><span id="attackDbV"></span></div><input type="range" id="attackDb" min="2" max="30" data-k><p class="hint" data-t="attackHint"></p></div>
        <div class="f"><div><label for="pitchConf" data-t="conf"></label><span id="pitchConfV"></span></div><input type="range" id="pitchConf" min="50" max="99" data-k><p class="hint" data-t="confHint"></p></div>
        <div class="f"><div><label for="releaseMs" data-t="release"></label><span id="releaseMsV"></span></div><input type="range" id="releaseMs" min="20" max="1000" step="10" data-k><p class="hint" data-t="releaseHint"></p></div>
      </details>
    </details>
    <details><summary><span data-t="stripSet"></span><small id="stripV"></small></summary>
      <div class="row"><label for="ledCount" data-t="ledCount"></label><select id="ledCount" data-k><option>8</option><option>10</option><option>16</option></select></div>
      <div class="row"><label for="reverse" data-t="reverse"></label><label class="sw"><input type="checkbox" id="reverse" data-k><i></i></label></div>
      <div class="f"><div><label for="ledMaxMa" data-t="maxMa"></label><span id="ledMaxMaV"></span></div><input type="range" id="ledMaxMa" min="100" max="1000" step="50" data-k><p class="hint" data-t="maxMaHint"></p></div>
      <div class="row"><label for="pitchLow" data-t="lowNote"></label><select id="pitchLow" data-k></select></div>
      <div class="row"><label for="pitchHigh" data-t="highNote"></label><select id="pitchHigh" data-k></select></div>
      <p class="hint" data-t="rangeHint"></p>
    </details>
    <details><summary><span data-t="saving"></span><small id="savingV"></small></summary>
      <div class="row"><label for="idleSec" data-t="idleAfter"></label><select id="idleSec" data-k><option>0</option><option>15</option><option>30</option><option>60</option><option>120</option><option>300</option></select></div>
      <div class="row" id="idleRow"><label for="idleMode" data-t="idleShow"></label><select id="idleMode" data-k></select></div>
      <p class="hint" data-t="idleHint"></p>
      <div class="row"><label for="wifiOffMin" data-t="wifiOff"></label><select id="wifiOffMin" data-k><option>0</option><option>5</option><option>10</option><option>30</option></select></div>
      <p class="hint" data-t="wifiOffHint"></p>
    </details>
  </div>

  <div class="card set">
    <details id="wifiSet"><summary><span data-t="wifiPass"></span><small id="wifiV"></small></summary>
      <p class="hint" id="wifiDefault" data-t="wifiDefault" hidden></p>
      <div class="row"><input type="text" id="wifiNew" maxlength="63" autocomplete="off" autocapitalize="none" autocorrect="off" spellcheck="false" data-ph="wifiNew"><button class="main" id="wifiGo" data-t="change"></button></div>
      <p class="hint" id="wifiStatus" role="status" data-t="wifiHint"></p>
    </details>
    <details id="updSet"><summary><span data-t="update"></span><small id="verV"></small></summary>
      <div id="updLocked" hidden><p class="hint" data-t="updLocked"></p><button id="updToWifi" data-t="updToWifi"></button></div>
      <div id="updBox"><div class="row"><input type="file" id="updFile" accept=".bin" data-aria="updHint"><button class="main" id="updGo" data-t="install"></button></div>
        <div class="row" id="updBar" hidden><div class="meter"><i id="updPct"></i></div></div>
        <p class="hint" id="updStatus" role="status" data-t="updHint"></p></div>
    </details>
    <details id="diag"><summary><span data-t="diag"></span><small id="diagV"></small></summary>
      <div class="row"><span><span data-t="input"></span> ()rawhtml" AUDIO_INPUT_PIN_LABEL R"rawhtml()</span><b class="chip" id="adcState">&ndash;</b></div>
      <canvas id="scope"></canvas>
      <div class="row"><label for="zoom" data-t="zoom"></label><label class="sw"><input type="checkbox" id="zoom" checked><i></i></label></div>
      <div class="row"><span data-t="pitch"></span><span id="pitchNow">&ndash;</span></div>
      <div class="row"><span data-t="bands"></span><div class="bands"><div class="meter"><i id="b0"></i></div><div class="meter"><i id="b1"></i></div><div class="meter"><i id="b2"></i></div></div></div>
      <div class="row"><span data-t="tempo"></span><span id="tempoNow">&ndash;</span></div>
      <div class="row"><span data-t="lastReset"></span><b class="chip" id="sysReset">&ndash;</b></div>
      <p class="hint" id="resetHint" data-t="resetHint" hidden></p>
      <div class="row"><span data-t="uptime"></span><span id="sysUp">&ndash;</span></div>
      <div class="row"><span data-t="memory"></span><span id="sysHeap">&ndash;</span></div>
      <p class="hint" id="rawStat"></p>
      <p class="hint" id="adcStat"></p>
    </details>
    <div class="row"><label for="language" data-t="language"></label><select id="language"><option value="tr">Türkçe</option><option value="en">English</option></select></div>
  </div>
  <div class="btns" style="margin-top:14px"><button class="red" id="reset" data-t="reset"></button></div>
</main>

<nav><div>
  <button data-tab="lights"><svg viewBox="0 0 24 24"><path d="M9 18h6M10 21h4M8.5 14.5a6 6 0 1 1 7 0c-.6.5-1 1-1 2v.5h-5v-.5c0-1-.4-1.5-1-2z"/></svg><span data-t="tabLights"></span></button>
  <button data-tab="tuner"><svg viewBox="0 0 24 24"><path d="M8 3v6a4 4 0 0 0 8 0V3M12 13v8"/></svg><span data-t="tabTuner"></span></button>
  <button data-tab="settings"><svg viewBox="0 0 24 24"><path d="M4 7h9M17 7h3M4 17h3M11 17h9"/><circle cx="15" cy="7" r="2"/><circle cx="9" cy="17" r="2"/></svg><span data-t="tabSettings"></span></button>
</div></nav>
<div id="toast" role="status"></div>

<script>
const I18N={
 en:{sec:"s",min:"min",off:"off",power:"LEDs on",connected:"Connected",offline:"No connection to the guitar. Check that your phone is on the GuitarRGB Wi-Fi.",notSaved:"The change did not reach the guitar.",tunerIsOn:"The tuner is on, so the LEDs show tuning.",turnOff:"Turn off",tabLights:"Lights",tabTuner:"Tuner",tabSettings:"Settings",
 brightness:"Brightness",tweak:"Customize",close:"Close",testPick:"Test pick",changed:"changed",star:"Favorite",effect:"Effect",speed:"Speed",trail:"Trail",color:"Color",colorIdle:"Color when no note is heard",noteColors:"Note colors",eachNote:"Choose a color for each note",saveOwn:"Save as your own look",ownName:"Name",save:"Save",saved:"Saved",undo:"Undo changes",deleteOwn:"Delete this look",deleteAsk:"Delete this look?",
 ps_name:"Enter a name first (up to 24 characters).",ps_full:"All 8 places are used. Delete one of your looks first.",ps_flash:"Could not be saved. Try again.",
 looks:"Looks",gPlay:"With guitar",gAmbient:"Ambient",gMine:"Mine",gNote:"Follows the note",gPick:"On every pick",gLoud:"Follows the loudness",favs:"Favorites",own:"Saved by you",favHint:"The button on the guitar goes through these.",favEmpty:"No favorites yet. Pick a look and tap ☆. The button on the guitar then goes through your favorites only.",ownEmpty:"Nothing saved yet. Pick a look, tap Customize and save it under your own name.",
 playString:"Play a string",inTune:"In tune",sharp:"too high",flat:"too low",tunerHint:"The LEDs show it too: the two in the middle turn green when the string is in tune. Your lights come back when you leave this page.",
 guitar:"Guitar sensitivity",level:"Level",levelHint:"Play normally: the bar should move around the middle and fill up on hard picks.",sens:"Sensitivity",fine:"Fine tuning",autoGate:"Filter noise automatically",autoGateHint:"Keeps hum and hiss from lighting the LEDs. Best left on.",gate:"Noise limit",calibrateHint:"Mute the strings and measure the noise",calibrate:"Measure",calibrating:"Measuring",calDone:"Done. Noise limit:",calFailed:"Could not measure. Check the guitar cable and try again.",attack:"Pick threshold",attackHint:"Lower notices softer picks, but may flash by itself.",conf:"Note certainty",confHint:"Lower shows more notes, but makes more mistakes.",release:"Fade after playing",releaseHint:"How long the light lingers when the sound falls.",
 stripSet:"LED strip",ledCount:"Number of LEDs",reverse:"Reverse direction",maxMa:"Current limit",maxMaHint:"Protects the LED power supply. Set it below what the supply can deliver.",lowNote:"Note at the start of the strip",highNote:"Note at the end of the strip",rangeHint:"Used by looks that place each note along the strip.",
 saving:"Power saving",idleAfter:"Calm lights when not playing for",idleShow:"Calm light",idleHint:"Your own look returns with the next note.",wifiOff:"Wi-Fi off when unused for",wifiOffHint:"To switch Wi-Fi back on, hold the button on the guitar for 3 seconds or restart it.",
 wifiPass:"Wi-Fi password",isDefault:"default, change it",isOwn:"changed",wifiDefault:"The default password is public, so anyone nearby could control your lights.",wifiNew:"New password",change:"Change",wifiHint:"8-63 characters, no accented letters. All your devices have to join again.",wifiConfirm:"Change the password to this? The guitar restarts and you have to join GuitarRGB again.",wifiInvalid:"Use 8-63 characters, no accented letters.",wifiSaved:"Saved. Join GuitarRGB again with the new password and reload this page.",wifiFailed:"Password not changed. Try again.",
 update:"Software update",updLocked:"Change the Wi-Fi password first. With the public one, anyone nearby could install software.",updToWifi:"Change the password",install:"Install",updHint:"Choose firmware.bin for this board and keep the power on.",updSending:"Sending",updRestart:"Installed, restarting. If nothing happens, join GuitarRGB again.",updTrial:"New software is running, checking it. Do not switch off yet.",updDone:"Done. Version:",updSame:"The version did not change. It was the same file, or the new one did not start and the old one came back. Version:",updLost:"No answer. Join GuitarRGB again and reload the page.",updPick:"Choose a file first.",up_no_slot:"This board has no room for updates. Install once over USB.",up_not_firmware:"This is not a firmware file.",up_wrong_board:"This file is for the other board.",up_too_large:"The file is too large.",up_write:"Writing failed. The old software is still in place.",up_check:"The file is damaged. The old software is still in place.",up_interrupted:"The connection was interrupted. The old software is still in place.",up_password:"Change the Wi-Fi password first.",
 diag:"Diagnostics",allFine:"no problems",problem:"look here",input:"Guitar input",zoom:"Zoom to signal",pitch:"Note",bands:"Low / mid / high",tempo:"Tempo",lastReset:"Last restart",resetHint:"The last restart was not normal. Often the power supply dips at high brightness: try a lower current limit.",uptime:"Running for",memory:"Free memory",lowest:"lowest",onset:"onset",attacks:"picks",adcNotRunning:"Not running",biasOff:"No input circuit (~1.65 V expected)",clipping:"Too loud",outOfRange:"Near the limit",noSignal:"No signal",good:"Good",crossings:"crossings/s",adcRail:"at the rail",out:"out of range",restarts:"input restarts",
 rst_poweron:"power on",rst_sw:"software / upload",rst_ext:"reset button",rst_panic:"crash",rst_int_wdt:"stopped responding (interrupt)",rst_task_wdt:"stopped responding",rst_wdt:"stopped responding",rst_brownout:"supply dip",rst_deepsleep:"wake from sleep",rst_sdio:"SDIO",rst_usb:"USB (upload)",rst_unknown:"unknown",
 language:"Language",reset:"Reset settings",resetAsk:"Reset all light and sensitivity settings? Your saved looks, favorites, LED count, current limit and Wi-Fi password are kept.",resetDone:"Settings reset"},
 tr:{sec:"sn",min:"dk",off:"kapalı",power:"Işıklar açık",connected:"Bağlı",offline:"Gitara ulaşılamıyor. Telefonunuzun GuitarRGB ağına bağlı olduğunu kontrol edin.",notSaved:"Değişiklik gitara ulaşmadı.",tunerIsOn:"Akort aleti açık, ışıklar akordu gösteriyor.",turnOff:"Kapat",tabLights:"Işıklar",tabTuner:"Akort",tabSettings:"Ayarlar",
 brightness:"Parlaklık",tweak:"Özelleştir",close:"Kapat",testPick:"Deneme vuruşu",changed:"değiştirildi",star:"Favori",effect:"Efekt",speed:"Hız",trail:"İz",color:"Renk",colorIdle:"Nota duyulmazken renk",noteColors:"Nota renkleri",eachNote:"Her notanın rengini ayrı seç",saveOwn:"Kendi görünümünüz olarak kaydedin",ownName:"Ad",save:"Kaydet",saved:"Kaydedildi",undo:"Değişikliği geri al",deleteOwn:"Bu görünümü sil",deleteAsk:"Bu görünüm silinsin mi?",
 ps_name:"Önce bir ad girin (en fazla 24 karakter).",ps_full:"8 yerin hepsi dolu. Önce kendi görünümlerinizden birini silin.",ps_flash:"Kaydedilemedi. Tekrar deneyin.",
 looks:"Görünümler",gPlay:"Gitarla",gAmbient:"Ortam",gMine:"Benim",gNote:"Notayı izler",gPick:"Her vuruşta",gLoud:"Ses şiddetini izler",favs:"Favoriler",own:"Kaydettikleriniz",favHint:"Gitardaki düğme bunlar arasında gezer.",favEmpty:"Henüz favori yok. Bir görünüm seçip ☆ işaretine dokunun. Gitardaki düğme yalnızca favorileriniz arasında gezer.",ownEmpty:"Henüz kayıt yok. Bir görünüm seçin, Özelleştir'e dokunun ve kendi adınızla kaydedin.",
 playString:"Bir tel çalın",inTune:"Akortlu",sharp:"tiz, gevşetin",flat:"pes, gerin",tunerHint:"Işıklar da gösterir: tel akortluyken ortadaki iki LED yeşil yanar. Bu sayfadan çıkınca ışıklarınız geri gelir.",
 guitar:"Gitar hassasiyeti",level:"Seviye",levelHint:"Normal çalın: çubuk ortalarda gezmeli, sert vuruşta dolmalı.",sens:"Hassasiyet",fine:"İnce ayar",autoGate:"Gürültüyü kendiliğinden süz",autoGateHint:"Cızırtının ışıkları yakmasını önler. Açık kalması önerilir.",gate:"Gürültü sınırı",calibrateHint:"Telleri susturup gürültüyü ölçün",calibrate:"Ölç",calibrating:"Ölçülüyor",calDone:"Tamam. Gürültü sınırı:",calFailed:"Ölçülemedi. Gitar kablosunu kontrol edip tekrar deneyin.",attack:"Vuruş eşiği",attackHint:"Düşükse hafif vuruşları da yakalar ama kendi kendine yanabilir.",conf:"Nota kesinliği",confHint:"Düşükse daha çok nota gösterir ama daha çok yanılır.",release:"Çalma bitince sönme",releaseHint:"Ses azalınca ışığın ne kadar oyalanacağı.",
 stripSet:"LED şeridi",ledCount:"LED sayısı",reverse:"Yönü ters çevir",maxMa:"Akım sınırı",maxMaHint:"LED güç kaynağını korur. Kaynağın verebildiğinden düşük seçin.",lowNote:"Şeridin başındaki nota",highNote:"Şeridin sonundaki nota",rangeHint:"Notayı şeritte bir yere koyan görünümler kullanır.",
 saving:"Güç tasarrufu",idleAfter:"Çalmayınca sakin ışığa geç",idleShow:"Sakin ışık",idleHint:"İlk notada kendi görünümünüz geri gelir.",wifiOff:"Kullanılmayan Wi-Fi'ı kapat",wifiOffHint:"Wi-Fi'ı geri açmak için gitardaki düğmeyi 3 saniye basılı tutun ya da gitarı kapatıp açın.",
 wifiPass:"Wi-Fi şifresi",isDefault:"varsayılan, değiştirin",isOwn:"değiştirildi",wifiDefault:"Varsayılan şifre herkese açık; yakındaki biri ışıklarınızı yönetebilir.",wifiNew:"Yeni şifre",change:"Değiştir",wifiHint:"8-63 karakter, Türkçe harf kullanmayın. Tüm cihazlarınızın yeniden bağlanması gerekir.",wifiConfirm:"Şifre bununla değiştirilsin mi? Gitar yeniden başlar, GuitarRGB ağına tekrar bağlanmanız gerekir.",wifiInvalid:"8-63 karakter girin, Türkçe harf kullanmayın.",wifiSaved:"Kaydedildi. GuitarRGB ağına yeni şifreyle bağlanıp sayfayı yenileyin.",wifiFailed:"Şifre değiştirilemedi. Tekrar deneyin.",
 update:"Yazılım güncelleme",updLocked:"Önce Wi-Fi şifresini değiştirin. Herkese açık şifreyle yakındaki biri yazılım yükleyebilir.",updToWifi:"Şifreyi değiştir",install:"Yükle",updHint:"Bu karta ait firmware.bin dosyasını seçin ve gücü kesmeyin.",updSending:"Gönderiliyor",updRestart:"Yüklendi, yeniden başlıyor. Devam etmezse GuitarRGB ağına tekrar bağlanın.",updTrial:"Yeni yazılım çalışıyor, kontrol ediliyor. Henüz kapatmayın.",updDone:"Tamamlandı. Sürüm:",updSame:"Sürüm değişmedi. Ya aynı dosya yüklendi ya da yenisi açılamadı ve eskisi geri geldi. Sürüm:",updLost:"Yanıt yok. GuitarRGB ağına tekrar bağlanıp sayfayı yenileyin.",updPick:"Önce bir dosya seçin.",up_no_slot:"Bu kartta güncelleme için yer yok. Bir kez USB ile yükleyin.",up_not_firmware:"Bu bir yazılım dosyası değil.",up_wrong_board:"Bu dosya diğer karta ait.",up_too_large:"Dosya çok büyük.",up_write:"Yazılamadı. Eski yazılım yerinde duruyor.",up_check:"Dosya bozuk. Eski yazılım yerinde duruyor.",up_interrupted:"Bağlantı kesildi. Eski yazılım yerinde duruyor.",up_password:"Önce Wi-Fi şifresini değiştirin.",
 diag:"Arıza tespiti",allFine:"sorun yok",problem:"buraya bakın",input:"Gitar girişi",zoom:"Sinyale yakınlaştır",pitch:"Nota",bands:"Bas / orta / tiz",tempo:"Tempo",lastReset:"Son yeniden başlama",resetHint:"Son yeniden başlama normal değildi. Çoğu zaman yüksek parlaklıkta güç kaynağı yetmez: akım sınırını düşürmeyi deneyin.",uptime:"Çalışma süresi",memory:"Boş bellek",lowest:"en az",onset:"atak",attacks:"vuruş",adcNotRunning:"Çalışmıyor",biasOff:"Giriş devresi yok (~1,65 V beklenir)",clipping:"Ses fazla yüksek",outOfRange:"Sınıra yakın",noSignal:"Sinyal yok",good:"İyi",crossings:"geçiş/sn",adcRail:"sınırda",out:"aralık dışı",restarts:"giriş yeniden başlatma",
 rst_poweron:"güç verildi",rst_sw:"yazılım / yükleme",rst_ext:"reset düğmesi",rst_panic:"çökme",rst_int_wdt:"yanıt kesildi (kesme)",rst_task_wdt:"yanıt kesildi",rst_wdt:"yanıt kesildi",rst_brownout:"besleme düştü",rst_deepsleep:"uykudan uyanma",rst_sdio:"SDIO",rst_usb:"USB (yükleme)",rst_unknown:"bilinmiyor",
 language:"Dil",reset:"Ayarları sıfırla",resetAsk:"Işık ve hassasiyet ayarlarının hepsi sıfırlansın mı? Kaydettiğiniz görünümler, favoriler, LED sayısı, akım sınırı ve Wi-Fi şifresi kalır.",resetDone:"Ayarlar sıfırlandı"}
};
const PRESET_NAMES={en:["Classic VU","Rainbow notes","Melody trail","Slide","Blues","Stage","Metal","Chill","Party","Campfire","Night ocean","Strobe","Sparks","Rhythm","Starry night","Police","Northern lights","Heartbeat","Peak meter","Explosion","Rain","Ice comet","Sunset","Lava lamp","Spectrum","Tone color","On the beat","Color wipe","Theater lights","Bouncing balls","Meteor","Juggle","Plasma","Confetti","Candle","Firework show","Fireworks","Thunder","Paint","Sound wave","Loud rainbow"],tr:["Klasik VU","Gökkuşağı notaları","Melodi izi","Kaydırma","Blues","Sahne","Metal","Sakin","Parti","Kamp ateşi","Gece okyanusu","Stroboskop","Kıvılcımlar","Ritim","Yıldızlı gece","Polis","Kuzey ışıkları","Kalp atışı","Tepe göstergesi","Patlama","Yağmur","Buz kuyruklu yıldızı","Gün batımı","Lav lambası","Spektrum","Ton rengi","Tempoda","Renk geçişi","Tiyatro ışığı","Zıplayan toplar","Meteor","Jonglör","Plazma","Konfeti","Mum","Havai fişek gösterisi","Havai fişek","Şimşek","Boya","Ses dalgası","Coşkulu gökkuşağı"]};
// One line per effect, by effect number (EffectMode in Config.h): name, then
// what it does. USES: the settings it needs: Speed, Trail, the single Color,
// the Note colors. The page only shows those.
const MODES={
 en:["Static color","Rainbow","Breathing","VU meter","Pitch color","Pitch position","Pitch direction","Note flow","Ripple","Twinkle","Scanner","Ocean","Lava","Peak flash","Sustain","Center VU","Fire","Sparkle","Comet","Step chase","Police lights","Northern lights","Pulse","Peak hold VU","Center burst","Note rain","Frequency bands","Tone color","On the beat","Color wipe","Theater chase","Bouncing balls","Meteor","Juggle","Plasma","Confetti","Candle","Firework show","Fireworks","Lightning","Paint","Sound wave","Loud rainbow"],
 tr:["Sabit renk","Gökkuşağı","Nefes alma","VU seviyesi","Nota rengi","Nota konumu","Nota yönü","Nota akışı","Dalga","Yıldız parıltısı","Tarayıcı","Okyanus","Lav","Tepe flaşı","Sürdürme","Ortadan VU","Ateş","Kıvılcım","Kuyruklu yıldız","Adımlı takip","Polis ışığı","Kuzey ışıkları","Nabız","Tepe tutmalı VU","Ortadan patlama","Nota yağmuru","Frekans bantları","Ton rengi","Tempoda","Renk geçişi","Tiyatro ışığı","Zıplayan toplar","Meteor","Jonglör","Plazma","Konfeti","Mum","Havai fişek gösterisi","Havai fişek","Şimşek","Boya","Ses dalgası","Coşkulu gökkuşağı"]};
const DESC={
 en:["One color on every LED.","Rainbow scrolling along the strip.","Static color slowly fading in and out.","Number of lit LEDs follows how hard you play.","Whole strip switches to the color of the current note.","A dot sits where the note falls between the lowest and highest note, leaving a trail as you move.","Bands travel up the strip as pitch rises and down as it falls. Holds still on a steady note.","Each note's color enters at one end and scrolls along, showing what you just played.","Each pick sends pulses outward from the note's position.","Random LEDs light in the static color and fade, like stars. Speed: how many. Trail: how long they glow.","One dot in the static color sweeps end to end with a fading tail.","Blues and greens drifting slowly along the strip.","Reds and oranges drifting slowly along the strip.","VU meter, plus a white flash on every pick.","Whole strip in the note color: bright on a pick, follows the ringing note, then fades. Trail: fade time.","Level bar grows from the middle out to both ends.","Flames rise from the start of the strip; playing and picks feed the fire. Trail: flame height.","Each pick lights random LEDs in the note color; harder picks, more sparks.","Each pick launches a comet in the note color; harder picks fly faster.","A block of 4 LEDs steps along the strip on every pick.","Strip halves flash red and blue in turn, two quick flashes each, like a police light.","Greens, teals and violets drift along the strip like the northern lights.","Each pick makes the strip beat like a heart in the note color. When you stop playing it keeps a slow, dim heartbeat in the static color.","Level bar in the note color with a white dot that holds the peak for a moment, then falls back.","Each pick bursts out from the middle toward both ends, further for harder picks.","Each pick drops a raindrop in the note color from the far end; it falls faster and faster and splashes at the start of the strip.","The strip is split into low (red), mid (green) and high (blue); each part grows with how much of it you play.","Whole strip in one color mixed from your tone: red when dark, green in the middle, blue when bright.","Picks up the tempo from your playing after a few steady picks, then the strip halves flash in turn on every beat. Until then each pick flashes the whole strip.","A new color sweeps over the previous one, end to end.","Every third LED lit, stepping along like the bulbs around a theater sign.","Three colored balls drop and bounce lower each time, then are thrown up again.","A bright meteor falls along the strip and its tail burns out unevenly.","Colored dots swing end to end and weave through each other.","Slow waves of color flow through each other.","Specks of random colors pop up and fade. Speed: how many.","Flickers like a candle flame.","Fireworks go up and burst by themselves, no playing needed.","Each pick sends up a rocket that bursts into sparks of the note's color; harder picks fly higher and burst wider.","Each pick strikes a few quick flashes along the strip; harder picks strike wider.","Each pick paints the strip in its note color, which stays until the next pick and slowly dries out.","Your loudness starts in the middle and travels out to both ends.","A rainbow that gets brighter and faster the louder you play, with white glitter on each pick."],
 tr:["Tüm LED'lerde tek renk.","Gökkuşağı şerit boyunca akar.","Sabit renk yavaşça yanıp söner.","Yanan LED sayısı çalma şiddetini gösterir.","Tüm şerit çalınan notanın rengine döner.","Nota, en düşük ve en yüksek nota arasındaki konumunda bir nokta olarak görünür ve hareket ettikçe iz bırakır.","Nota yükseldikçe ışık bantları şeritte yukarı, alçaldıkça aşağı gider; nota sabitken durur.","Her notanın rengi şeridin bir ucundan girip ilerler; çaldığınız notaları gösterir.","Her tel çekişinde nota konumundan dışarı dalgalar yayılır.","Rastgele LED'ler yıldızlar gibi sabit renkte yanıp söner. Hız: yıldız sayısı. İz: parıltı süresi.","Sabit renkte bir nokta, soluk bir iz bırakarak şeridin başından sonuna tarar.","Mavi ve yeşiller şerit boyunca yavaşça akar.","Kırmızı ve turuncular şerit boyunca yavaşça akar.","VU seviyesi ve her tel çekişinde beyaz flaş.","Tüm şerit nota renginde parlar, çalınan notayı takip eder ve söner. İz ayarı sönme süresidir.","Seviye çubuğu ortadan iki uca doğru büyür.","Şeridin başında alevler yükselir; çalma ve tel çekişleri ateşi besler. İz ayarı alev yüksekliğidir.","Her tel çekişi nota renginde rastgele kıvılcımlar üretir; sert çekiş daha çok kıvılcım verir.","Her tel çekişi nota renginde bir kuyruklu yıldız başlatır; sert çekiş daha hızlı uçurur.","Dört LED'lik bir blok her tel çekişinde şerit boyunca ilerler.","Şeridin iki yarısı sırayla kırmızı ve mavi çakar; her tarafta iki kısa çakma, polis ışığı gibi.","Yeşil, turkuaz ve mor tonlar kuzey ışıkları gibi şerit boyunca süzülür.","Her tel çekişinde şerit nota renginde kalp gibi atar. Çalmayı bırakınca sabit renkte yavaş ve sönük bir nabız devam eder.","Nota renginde seviye çubuğu; beyaz nokta tepe seviyesinde bir süre durur, sonra geri düşer.","Her tel çekişi ortadan iki uca doğru patlar; sert çekişte daha uzağa ulaşır.","Her tel çekişi şeridin uzak ucundan nota renginde bir damla bırakır; damla hızlanarak düşer ve şeridin başında sıçrar.","Şerit bas (kırmızı), orta (yeşil) ve tiz (mavi) olarak bölünür; her bölüm o seslerin gücüne göre büyür.","Tüm şerit tonunuzdan karışan tek renkte yanar: kalın tonda kırmızı, ortada yeşil, parlak tonda mavi.","Birkaç düzenli vuruştan tempoyu yakalar ve şeridin iki yarısını her vuruşta sırayla yakar. Tempo bulunana kadar her tel çekişi tüm şeridi yakar.","Yeni bir renk, öncekinin üstünü baştan sona örter.","Üç LED'den biri yanar ve tabela ampulleri gibi adım adım ilerler.","Üç renkli top düşer, her seferinde daha az zıplar, sonra yeniden havalanır.","Parlak bir meteor şerit boyunca düşer, kuyruğu düzensizce yanıp söner.","Renkli noktalar uçtan uca salınır ve birbirinin içinden geçer.","Yavaş renk dalgaları birbirinin içinden akar.","Rastgele renkli benekler belirip söner. Hız: benek sayısı.","Mum alevi gibi titrer.","Havai fişekler siz çalmadan kendiliğinden yükselip patlar.","Her vuruş bir roket fırlatır, roket nota renginde kıvılcımlara patlar. Sert vuruş daha yükseğe çıkar, daha geniş patlar.","Her vuruşta şeritte birkaç hızlı şimşek çakar; sert vuruşta daha geniş çakar.","Her vuruş şeridi kendi nota rengine boyar; renk sonraki vuruşa kadar kalır ve yavaşça solar.","Çalma şiddetiniz ortadan başlar ve iki uca doğru yayılır.","Siz sert çaldıkça parlayıp hızlanan gökkuşağı; her vuruşta beyaz ışıltı saçar."]
};
const USES=["c","s","sc","","n","tn","stn","stn","stn","stc","stc","s","s","n","tcn","","t","tcn","stcn","tcn","s","s","stcn","scn","stcn","stcn","t","","tcn","sn","sc","stn","stn","stn","s","stn","sc","stn","stcn","cn","stcn","scn","s"];
// Effects by what drives them; the looks are grouped the same way.
const GROUPS={gNote:[4,5,6,7,14,27],gPick:[8,13,17,18,19,22,24,25,28,38,39,40],gLoud:[3,15,16,23,26,41,42],gAmbient:[0,1,2,9,10,11,12,20,21,29,30,31,32,33,34,35,36,37]};
const RAIN=["#ff0000","#ff7f00","#ffff00","#7fff00","#00ff00","#00ff7f","#00ffff","#007fff","#0000ff","#7f00ff","#ff00ff","#ff007f"];
const PALETTES=[["Rainbow","Renkli",RAIN],
 ["Fire","Ateş",["#ff0000","#ff2200","#ff4800","#ff6a00","#ff8c00","#ffb200","#ffd400","#ffb200","#ff8c00","#ff6a00","#ff4800","#ff2200"]],
 ["Ice","Buz",["#00ffff","#00d4ff","#00aaff","#007fff","#0055ff","#002aff","#0000ff","#002aff","#0055ff","#007fff","#00aaff","#00d4ff"]],
 ["Neon","Neon",["#ff00ff","#00ffff","#aaff00","#ff0080","#00ff80","#ffff00","#8000ff","#00aaff","#ff5500","#ff00aa","#00ff00","#0055ff"]],
 ["Sunset","Gün batımı",["#ff0000","#ff3300","#ff6600","#ff9900","#ff6633","#ff3366","#ff0066","#cc0099","#9900cc","#cc0099","#ff0066","#ff3333"]]];
// Colors of the effects that bring their own, for the bar on each look.
const VU=["#00ff00","#ffff00","#ff0000"],OWN={1:RAIN,3:VU,15:["#ff0000","#ffff00","#00ff00","#ffff00","#ff0000"],11:["#001a66","#0055aa","#00c0d0","#003388"],12:["#400000","#cc1100","#ff8800","#660000"],16:["#ffee66","#ff8800","#cc1100","#300000"],20:["#ff0000","#ff0000 50%","#0033ff 50%","#0033ff"],21:["#00c060","#00a0a0","#7030d0"],26:["#ff1400","#00ff28","#003cff"],27:["#ff1400","#00ff28","#003cff"],34:["#6000ff","#0060ff","#00e080","#e0c000","#ff2060"],42:RAIN};
const NOTES=["C","C#","D","D#","E","F","F#","G","G#","A","A#","B"];

const $=id=>document.getElementById(id), all=q=>document.querySelectorAll(q);
let language=localStorage.getItem("guitarRgbLanguage")||(navigator.language.toLowerCase().startsWith("tr")?"tr":"en");
if(language!=="tr"&&language!=="en")language="en";
const t=k=>I18N[language][k]||I18N.en[k]||k;
const noteName=m=>NOTES[m%12]+(Math.floor(m/12)-1);
const grad=c=>`linear-gradient(90deg,${c.length>1?c.join():c[0]+","+c[0]})`;
const same=(a,b)=>String(a).toLowerCase()===String(b).toLowerCase();
const post=(url,body)=>fetch(url,{method:"POST",headers:{"Content-Type":"application/json"},body:body?JSON.stringify(body):""});

// ---- State: cfg mirrors the board's settings. Controls never talk to each
// other: change() updates cfg, draw() shows it, send() posts only what changed.
let cfg=null, presets=null, sys=null, tab="lights", group=null;
let base=-1;          // look the current settings started from, -1 = none
let rev=null, pend={}, timer=null, busy=false, editAt=0, updating=false;

let toastTimer;
function toast(s){$("toast").textContent=s;$("toast").classList.add("on");clearTimeout(toastTimer);toastTimer=setTimeout(()=>$("toast").classList.remove("on"),3000);}

function change(p){
  Object.assign(cfg,p);Object.assign(pend,p);
  editAt=Date.now();draw();
  if(!timer)timer=setTimeout(send,120);   // while dragging: at most one request per 120 ms
}
async function send(){
  clearTimeout(timer);timer=null;
  while(busy)await new Promise(r=>setTimeout(r,20));
  if(!Object.keys(pend).length)return true;
  const body=pend;pend={};busy=true;
  try{
    const r=await post("/api/config",body);
    if(!r.ok)throw 0;
    const n=(await r.json()).rev;
    rev=n===rev+1?n:null;   // more than this one change: something else changed too, read it all again
    return true;
  }catch(e){toast(t("notSaved"));rev=null;return false;}   // the next poll reads the real settings back
  finally{busy=false;}
}
function setCfg(c){rev=c.rev;cfg=c;draw();}
async function load(){
  const at=editAt;
  try{
    const c=await (await fetch("/api/config")).json();
    if(at===editAt)setCfg(c);   // edited meanwhile: c may be older than the edit, the next poll reads again
  }catch(e){}
}

// ---- Looks
const lookOf=id=>!presets?null:id>=100?(presets.user.find(u=>u.id===id)||{}).look:presets.looks[id];
const lookName=id=>id>=100?(presets.user.find(u=>u.id===id)||{}).name:PRESET_NAMES[language][id]||presets.presets[id];
const isLook=l=>!!l&&Object.keys(l).every(k=>k==="noteColors"?l[k].every((c,i)=>same(c,cfg[k][i])):same(l[k],cfg[k]));
function findBase(){
  if(!presets||!cfg)return;
  if(isLook(lookOf(base)))return;
  const id=[...presets.user.map(u=>u.id),...presets.looks.keys()].find(i=>isLook(lookOf(i)));
  if(id!==undefined)base=id;
  else if(!lookOf(base)||lookOf(base).mode!==cfg.mode)base=-1;   // another effect: no longer that look
}
const colorsOf=l=>OWN[l.mode]||(USES[l.mode]&&USES[l.mode].includes("n")&&l.noteColors)||[l.staticColor||cfg.staticColor];

function drawLooks(){
  if(!presets||!cfg)return;
  const box=$("looks"),amb=l=>GROUPS.gAmbient.includes(l.mode);
  if(!group)group=amb(cfg)?"amb":"play";
  all("#seg button").forEach(b=>b.setAttribute("aria-pressed",b.dataset.g===group));
  box.replaceChildren();
  const add=(title,ids,text)=>{
    if(title){const h=document.createElement("h2");h.textContent=t(title);box.append(h);}
    if(text){const p=document.createElement("p");p.className=ids.length?"hint":"empty";p.textContent=t(text);box.append(p);}
    const g=document.createElement("div");g.className="looks";
    for(const id of ids){
      const b=document.createElement("button"),i=document.createElement("i"),s=document.createElement("span");
      b.className="look";b.dataset.id=id;i.style.background=grad(colorsOf(lookOf(id)));
      s.textContent=lookName(id);   // own names are plain text, never HTML
      s.classList.toggle("fav",presets.fav.includes(id));
      b.classList.toggle("on",id===base);b.setAttribute("aria-pressed",id===base);
      b.append(i,s);b.onclick=()=>applyLook(id);g.append(b);
    }
    box.append(g);
  };
  const built=[...presets.looks.keys()], is=k=>built.filter(i=>GROUPS[k].includes(presets.looks[i].mode));
  if(group==="amb"){add("",is("gAmbient"));box.firstChild.style.marginTop="14px";}
  else if(group==="play")["gNote","gPick","gLoud"].forEach(k=>add(k,is(k)));
  else{
    add("favs",presets.fav,presets.fav.length?"favHint":"favEmpty");
    add("own",presets.user.map(u=>u.id),presets.user.length?"":"ownEmpty");
  }
}
async function applyLook(id){
  if(!await send())return;
  try{
    const r=await post("/api/preset?i="+id);
    if(!r.ok)throw 0;
    base=id;editAt=Date.now();setCfg(await r.json());
  }catch(e){toast(t("notSaved"));}
}
// Changes to the list return the new list, or {"error"}.
async function editLooks(url,body){
  try{
    const r=await post(url,body),d=await r.json();
    if(!r.ok)return d.error||"flash";
    presets=d;if(d.saved!==undefined)base=d.saved;
    draw();return "";
  }catch(e){return "flash";}
}
$("star").onclick=async()=>{if(await editLooks(`/api/preset/fav?i=${base}&on=${presets.fav.includes(base)?0:1}`))toast(t("notSaved"));};
$("undo").onclick=()=>applyLook(base);
$("ownDel").onclick=async()=>{
  if(!confirm(t("deleteAsk")+"\n\n"+lookName(base)))return;
  if(await editLooks("/api/preset/delete?i="+base))toast(t("notSaved"));
};
$("ownSave").onclick=async()=>{
  const n=$("ownName").value.trim();
  if(!n){toast(t("ps_name"));$("ownName").focus();return;}
  if(!await send())return;
  const err=await editLooks("/api/preset/save",{name:n});
  toast(err?t("ps_"+err):t("saved")+": "+n);
  if(!err){$("ownName").value="";group="mine";drawLooks();}
};
all("#seg button").forEach(b=>b.onclick=()=>{group=b.dataset.g;drawLooks();});
$("tweak").onclick=()=>{const open=$("tweakBox").hidden;$("tweakBox").hidden=!open;$("tweak").setAttribute("aria-expanded",open);$("tweak").textContent=t(open?"close":"tweak");};

// ---- Drawing
const time=s=>!s?t("off"):s%60?s+" "+t("sec"):s/60+" "+t("min");
function draw(){
  if(!cfg)return;
  findBase();
  for(const el of all("[data-k]")){
    const v=cfg[el.id];
    if(el.type==="checkbox")el.checked=v;
    else{
      // A value set over serial may not be in the list.
      if(el.tagName==="SELECT"&&![...el.options].some(o=>+o.value===v))el.add(new Option(v,v));
      el.value=v;
    }
  }
  for(const o of $("idleSec").options)o.textContent=time(+o.value);
  for(const o of $("wifiOffMin").options)o.textContent=time(o.value*60);
  $("power").checked=cfg.power;
  // Current look
  const on=base>=0&&presets, edited=on&&!isLook(lookOf(base)), uses=USES[cfg.mode]||"", amb=GROUPS.gAmbient.includes(cfg.mode);
  $("nowName").textContent=on?lookName(base):MODES[language][cfg.mode]||"–";
  $("nowTag").hidden=!edited;
  $("nowDesc").textContent=DESC[language][cfg.mode]||"";
  const fav=on&&presets.fav.includes(base);
  $("star").hidden=!on||edited;$("star").setAttribute("aria-pressed",!!fav);$("star").textContent=fav?"★":"☆";
  $("hit").hidden=amb;
  $("undo").hidden=!edited;$("ownDel").hidden=!(on&&base>=100);
  all("[data-use]").forEach(el=>el.hidden=!uses.includes(el.dataset.use));
  $("colorLabel").textContent=t(amb?"color":"colorIdle");
  all("[data-note]").forEach(el=>el.value=cfg.noteColors[+el.dataset.note]);
  all("#pals button").forEach((b,i)=>b.classList.toggle("on",PALETTES[i][2].every((c,k)=>same(c,cfg.noteColors[k]))));
  // Values
  const put=(id,v)=>$(id+"V").textContent=v;
  put("brightness",Math.round(cfg.brightness/2.55)+" %");
  put("speed",cfg.speed);put("trail",cfg.trail);
  $("sens").value=-cfg.fullDb;put("sens",Math.round(-cfg.fullDb*2.5)+" %");put("guitar",Math.round(-cfg.fullDb*2.5)+" %");
  put("gateDb",cfg.gateDb+" dB");put("attackDb",cfg.attackDb+" dB");put("pitchConf",cfg.pitchConf+" %");put("releaseMs",cfg.releaseMs+" "+"ms");
  put("ledMaxMa",cfg.ledMaxMa+" mA");put("strip",cfg.ledCount+" LED");
  put("saving",time(cfg.idleSec||cfg.wifiOffMin*60));
  $("manualGate").hidden=cfg.autoGate;
  $("idleRow").hidden=!cfg.idleSec;
  drawLooks();
}
function drawSys(){
  if(!sys)return;
  const p=n=>String(n).padStart(2,"0");
  $("wifiDefault").hidden=!sys.defaultPass;
  $("wifiV").textContent=t(sys.defaultPass?"isDefault":"isOwn");$("wifiV").className=sys.defaultPass?"warn":"";
  $("updLocked").hidden=!sys.defaultPass;$("updBox").hidden=sys.defaultPass;
  $("updGo").disabled=updating;
  $("verV").textContent=sys.version;
  $("diagV").textContent=t(sys.abnormal?"problem":"allFine");$("diagV").className=sys.abnormal?"warn":"";
  document.querySelector("[data-tab=settings]").classList.toggle("badge",sys.abnormal);
  const c=$("sysReset");c.textContent=t("rst_"+sys.reset);c.className="chip "+(sys.abnormal?"bad":"ok");
  $("resetHint").hidden=!sys.abnormal;
  $("sysUp").textContent=`${Math.floor(sys.up/3600)}:${p(Math.floor(sys.up/60)%60)}:${p(sys.up%60)}`;
  $("sysHeap").textContent=`${Math.round(sys.heap/1024)} KB (${t("lowest")} ${Math.round(sys.minHeap/1024)} KB)`;
}
function drawText(){
  document.documentElement.lang=language;$("language").value=language;
  all("[data-t]").forEach(el=>el.textContent=t(el.dataset.t));
  all("[data-aria]").forEach(el=>el.setAttribute("aria-label",t(el.dataset.aria)));
  all("[data-ph]").forEach(el=>{el.placeholder=t(el.dataset.ph);el.setAttribute("aria-label",t(el.dataset.ph));});
  $("ownName").placeholder=t("ownName");$("star").setAttribute("aria-label",t("star"));
  if(!$("tweakBox").hidden)$("tweak").textContent=t("close");
  const modes=k=>GROUPS[k].map(m=>`<option value="${m}">${MODES[language][m]}</option>`).join("");
  $("mode").innerHTML=Object.keys(GROUPS).map(k=>`<optgroup label="${t(k)}">${modes(k)}</optgroup>`).join("");
  $("idleMode").innerHTML=modes("gAmbient");
  $("pals").innerHTML=PALETTES.map(p=>`<button><i style="background:${grad(p[2])}"></i>${p[language==="tr"?1:0]}</button>`).join("");
  all("#pals button").forEach((b,i)=>b.onclick=()=>change({noteColors:[...PALETTES[i][2]]}));
  draw();drawSys();drawLink();
}

// ---- Controls
const range=(a,b)=>{let s="";for(let m=a;m<=b;m++)s+=`<option value="${m}">${noteName(m)}</option>`;return s;};
$("pitchLow").innerHTML=range(28,95);$("pitchHigh").innerHTML=range(29,96);
$("notes").innerHTML=NOTES.map((n,i)=>`<label><input type="color" data-note="${i}">${n}</label>`).join("");
document.addEventListener("input",e=>{
  const el=e.target;
  if(!cfg)return;
  if(el.dataset.note!==undefined){const c=[...cfg.noteColors];c[+el.dataset.note]=el.value;change({noteColors:c});return;}
  if(el.id==="power"){change({power:el.checked});return;}
  if(el.id==="sens"){const v=-el.value;change(cfg.gateDb>v-6?{fullDb:v,gateDb:v-6}:{fullDb:v});return;}   // the board keeps 6 dB between them
  if(el.dataset.k===undefined)return;
  const v=el.type==="checkbox"?el.checked:el.type==="color"?el.value:+el.value, p={[el.id]:v};
  if(el.id==="gateDb"&&cfg.fullDb<v+6)p.fullDb=Math.min(0,v+6);
  if(el.id==="pitchLow"&&cfg.pitchHigh<=v)p.pitchHigh=v+1;
  if(el.id==="pitchHigh"&&cfg.pitchLow>=v)p.pitchLow=v-1;
  change(p);
});
$("language").onchange=e=>{language=e.target.value;localStorage.setItem("guitarRgbLanguage",language);drawText();};
$("hit").onclick=()=>post("/api/hit").catch(()=>toast(t("notSaved")));
$("reset").onclick=async()=>{
  if(!confirm(t("resetAsk")))return;
  try{base=-1;pend={};editAt=Date.now();setCfg(await (await post("/api/reset")).json());toast(t("resetDone"));}
  catch(e){toast(t("notSaved"));}
};

// ---- Pages. The tuner runs on the LEDs exactly while its page is open.
let tunerAt=0;
function tuner(on){tunerAt=Date.now();return fetch("/api/tuner?on="+(on?1:0),{method:"POST",keepalive:true}).catch(()=>{});}
function show(name){
  if(tab===name)return;
  if(name==="tuner")tuner(true);else if(tab==="tuner")tuner(false);
  tab=name;
  for(const p of ["lights","tuner","settings"])$("p-"+p).hidden=p!==name;
  all("nav button").forEach(b=>b.dataset.tab===name?b.setAttribute("aria-current","page"):b.removeAttribute("aria-current"));
  scrollTo(0,0);
}
all("nav button").forEach(b=>b.onclick=()=>show(b.dataset.tab));
$("tunerOff").onclick=()=>{tuner(false);$("tunerNote").hidden=true;};
addEventListener("pagehide",()=>{if(tab==="tuner")tuner(false);});
function drawTuner(d){
  const recent=Date.now()-tunerAt<1000;
  $("tunerNote").hidden=tab==="tuner"||!d.tuner||recent;
  if(tab!=="tuner")return;
  if(!d.tuner&&!recent)tuner(true);   // the board restarted, or another phone left the tuner
  const heard=d.note>=0, ok=heard&&Math.abs(d.cents)<=3;
  $("tNote").textContent=heard?noteName(d.note):"–";
  $("tCents").textContent=!heard?t("playString"):ok?t("inTune"):`${d.cents>0?"+":""}${Math.round(d.cents)} · ${t(d.cents>0?"sharp":"flat")}`;
  $("tNote").classList.toggle("in",ok);$("tCents").classList.toggle("in",ok);
  $("tNeedle").hidden=!heard;$("tNeedle").style.left=50+Math.max(-50,Math.min(50,d.cents))+"%";
}

// ---- Live data: the LEDs always, the rest only where it is visible.
let fails=0, lastAttacks=null;
function drawLink(){
  const bad=fails>=4;
  $("offline").hidden=!bad||updating;
  $("link").className="link "+(bad?"bad":cfg?"ok":"");
  $("link").setAttribute("aria-label",t(bad?"offline":"connected"));
}
async function poll(){
  if(!document.hidden&&!updating){
    try{
      const c=new AbortController(),k=setTimeout(()=>c.abort(),4000);
      const d=await (await fetch("/api/leds",{signal:c.signal})).json(),s=$("strip");clearTimeout(k);
      if(s.children.length!==d.leds.length)s.innerHTML="<i></i>".repeat(d.leds.length);
      d.leds.forEach((h,i)=>{const b=s.children[i];b.style.background=h;b.style.boxShadow=`0 0 8px ${h}`;});
      if(tab==="settings"){
        $("meter").style.width=(d.level*100).toFixed(0)+"%";
        if(lastAttacks!==null&&d.attacks!==lastAttacks){const a=$("attackDot");a.classList.add("on");setTimeout(()=>a.classList.remove("on"),150);}
        d.bands.forEach((v,i)=>$("b"+i).style.width=(v*100).toFixed(0)+"%");
        $("tempoNow").textContent=d.bpm>0?Math.round(d.bpm)+" BPM":"–";
        $("pitchNow").textContent=d.note>=0?`${noteName(d.note)} ${d.cents>=0?"+":""}${Math.round(d.cents)}¢ · ${Math.round(d.conf*100)}%`:"–";
        $("rawStat").textContent=`${d.db.toFixed(1)} dB · ${t("gate")} ${d.gate.toFixed(1)} dB · ${t("onset")} ${d.rise.toFixed(1)} dB · ${d.attacks} ${t("attacks")}`;
      }
      lastAttacks=d.attacks;
      drawTuner(d);
      // Changed elsewhere: the button on the guitar, USB, another phone.
      if(d.rev!==rev&&!timer&&!busy&&Date.now()-editAt>700)await load();
      if(!presets)await loadPresets();
      if(!sys)await loadSys();
      fails=0;
    }catch(e){fails++;}
    drawLink();
  }
  setTimeout(poll,150);
}
async function loadPresets(){presets=await (await fetch("/api/presets")).json();draw();}
async function loadSys(){sys=await (await fetch("/api/system")).json();drawSys();}

function drawAdc(d){
  const cv=$("scope"),dpr=window.devicePixelRatio||1,W=cv.clientWidth,H=cv.clientHeight;
  if(cv.width!==Math.round(W*dpr)){cv.width=Math.round(W*dpr);cv.height=Math.round(H*dpr);}
  const g=cv.getContext("2d");
  g.setTransform(dpr,0,0,dpr,0,0);
  g.clearRect(0,0,W,H);
  const s=d.s||[];
  if(s.length>1){
    let lo=0,hi=4095;
    if($("zoom").checked){
      const mean=s.reduce((a,b)=>a+b,0)/s.length;
      let dev=64;
      for(const v of s)dev=Math.max(dev,Math.abs(v-mean)*1.25);
      lo=mean-dev;hi=mean+dev;
    }
    const y=v=>H-(v-lo)/(hi-lo)*H;
    g.fillStyle="rgba(122,37,48,.45)";   // outside the ADC's accurate range
    if(d.hi<hi)g.fillRect(0,0,W,Math.max(0,y(d.hi)));
    if(d.lo>lo){const top=Math.min(H,y(d.lo));g.fillRect(0,top,W,H-top);}
    g.strokeStyle="#5b8cff";g.lineWidth=1.5;g.beginPath();
    s.forEach((v,i)=>{const x=i/(s.length-1)*W;i?g.lineTo(x,y(v)):g.moveTo(x,y(v));});
    g.stroke();
  }
  $("adcStat").textContent=`DC ${d.dc.toFixed(3)} V · p-p ${d.p2p.toFixed(3)} V · RMS ${d.rms.toFixed(3)} V · `+
    `${(d.rate/1000).toFixed(2)} kHz · ${d.zc.toFixed(0)} ${t("crossings")} · ${t("adcRail")} ${d.clip} · ${t("out")} ${d.out} · ${t("restarts")} ${d.restarts}`;
  let st="good",cls="ok";
  if(!d.running){st="adcNotRunning";cls="bad";}
  else if(d.dc<1.4||d.dc>1.9){st="biasOff";cls="bad";}
  else if(d.clip>0){st="clipping";cls="bad";}
  else if(d.out>0){st="outOfRange";cls="info";}
  else if(d.p2p<0.02){st="noSignal";cls="info";}
  $("adcState").textContent=t(st);$("adcState").className="chip "+cls;
}
const diagOpen=()=>!document.hidden&&!updating&&tab==="settings"&&$("diag").open;
async function pollAdc(){if(diagOpen()){try{drawAdc(await (await fetch("/api/adc")).json());}catch(e){}}setTimeout(pollAdc,200);}
async function pollSys(){if(diagOpen()){try{await loadSys();}catch(e){}}setTimeout(pollSys,2000);}

// ---- Setup actions
$("calibrate").onclick=async()=>{
  const out=$("calStatus");$("calibrate").disabled=true;out.textContent=t("calibrating")+"…";
  try{
    if(!await send()||!(await post("/api/calibrate")).ok)throw 0;
    for(;;){
      await new Promise(r=>setTimeout(r,250));
      const c=await (await fetch("/api/calibrate")).json();
      if(c.active){out.textContent=`${t("calibrating")} (${c.windows}/${c.total})`;continue;}
      if(!c.done)throw 0;
      editAt=0;await load();out.textContent=`${t("calDone")} ${c.gateDb} dB`;break;
    }
  }catch(e){out.textContent=t("calFailed");}
  $("calibrate").disabled=false;
};
$("wifiGo").onclick=async()=>{
  const p=$("wifiNew").value,out=$("wifiStatus");
  if(!/^[\x20-\x7e]{8,63}$/.test(p)){out.textContent=t("wifiInvalid");return;}
  if(!confirm(t("wifiConfirm")+"\n\n"+p))return;
  try{
    const r=await post("/api/wifi",{password:p});
    out.textContent=t(r.ok?"wifiSaved":"wifiFailed");
    if(r.ok){$("wifiNew").value="";sys=null;}
  }catch(e){out.textContent=t("wifiFailed");}
};
$("updToWifi").onclick=()=>{$("wifiSet").open=true;$("wifiNew").focus();};
// Software update: send the file, then wait for the board to come back.
const updSay=(k,extra)=>$("updStatus").textContent=t(k)+(extra||"");
function updSend(file){
  return new Promise(done=>{
    const x=new XMLHttpRequest(),f=new FormData();
    f.append("firmware",file,"firmware.bin");
    x.open("POST","/api/update?size="+file.size);
    x.setRequestHeader("X-Guitar","1");
    x.upload.onprogress=e=>{const p=Math.round(100*e.loaded/e.total);$("updPct").style.width=p+"%";updSay("updSending",` ${p}%`);};
    x.onload=()=>{let e="interrupted";try{const r=JSON.parse(x.responseText);e=r.ok?"":r.error;}catch(_){}done(e);};
    x.onerror=()=>done("interrupted");
    x.send(f);
  });
}
$("updGo").onclick=async()=>{
  const file=$("updFile").files[0];
  if(!file){updSay("updPick");return;}
  const before=sys&&sys.version;
  updating=true;$("updGo").disabled=true;$("updBar").hidden=false;
  const err=await updSend(file);
  if(err)updSay("up_"+err);
  else{
    updSay("updRestart");
    let ok=false;
    for(let i=0;i<45&&!ok;i++){
      await new Promise(r=>setTimeout(r,2000));
      try{
        const c=new AbortController(),k=setTimeout(()=>c.abort(),3000);
        const s=await (await fetch("/api/system",{signal:c.signal})).json();clearTimeout(k);
        if(i===0&&s.up>30)continue;   // still the old firmware, about to restart
        sys=s;
        if(s.trial)updSay("updTrial");
        else{
          updSay(s.version===before?"updSame":"updDone"," "+s.version);ok=true;
          if(s.version!==before)setTimeout(()=>location.reload(),4000);   // the new firmware brings its own page
        }
      }catch(e){}
    }
    if(!ok)updSay("updLost");
  }
  updating=false;$("updBar").hidden=true;$("updPct").style.width=0;drawSys();
};

document.querySelector("[data-tab=lights]").setAttribute("aria-current","page");
$("strip").innerHTML="<i></i>".repeat(16);
drawText();
load().then(poll);
pollAdc();
pollSys();
</script>
</body></html>
)rawhtml";

static void handleRoot() { server.send_P(200, "text/html", INDEX_HTML); }

// The settings plus their revision. /api/leds repeats the revision, so an open
// page notices changes made elsewhere (guitar button, USB serial, another phone).
static void sendConfig() {
  const String s = ConfigStore::toJson();
  server.send(200, "application/json", String("{\"rev\":") + ConfigStore::revision() + "," + s.substring(1));
}

static void handleGetConfig() { sendConfig(); }

static void handlePostConfig() {
  String err;
  if (ConfigStore::fromJson(server.arg("plain"), err)) {
    ConfigStore::requestSave();
    server.send(200, "application/json", String("{\"ok\":true,\"rev\":") + ConfigStore::revision() + "}");
  } else {
    JsonDocument doc;
    doc["ok"] = false;
    doc["error"] = err;
    String body;
    serializeJson(doc, body);
    server.send(400, "application/json", body);
  }
}

static void handleReset() {
  // The LED count and current limit describe the hardware, not an effect: keep them.
  const Settings keep = ConfigStore::snapshot();
  ConfigStore::setDefaults();
  String err;
  ConfigStore::fromJson(String("{\"ledCount\":") + keep.ledCount + ",\"ledMaxMa\":" + keep.ledMaxMa + "}", err);
  ConfigStore::save();
  sendConfig();
}

// The preset list, also returned by every change to it. saved = id just saved.
// The looks let the page draw their colors and recognize the one in use.
static void sendPresets(int saved = -1) {
  JsonDocument doc;
  JsonArray builtIn = doc["presets"].to<JsonArray>();
  JsonArray looks   = doc["looks"].to<JsonArray>();
  JsonArray user    = doc["user"].to<JsonArray>();
  JsonArray fav     = doc["fav"].to<JsonArray>();
  for (int id = 0; id < Presets::builtInCount(); id++) {
    builtIn.add(Presets::name(id));
    looks.add(serialized(Presets::look(id)));
    if (Presets::isFavorite(id)) fav.add(id);
  }
  for (int i = 0; i < Presets::USER_SLOTS; i++) {
    const int    id   = Presets::USER_BASE + i;
    const String name = Presets::name(id);
    if (!name.length()) continue;
    JsonObject u = user.add<JsonObject>();
    u["id"]   = id;
    u["name"] = name;
    u["look"] = serialized(Presets::look(id));
    if (Presets::isFavorite(id)) fav.add(id);
  }
  doc["slots"] = Presets::USER_SLOTS;
  if (saved >= 0) doc["saved"] = saved;
  String body;
  serializeJson(doc, body);
  server.send(200, "application/json", body);
}

static void sendError(int code, const char* error) {
  server.send(code, "application/json", String("{\"ok\":false,\"error\":\"") + error + "\"}");
}

// Preset id from ?i=, or -1: toInt() would turn a missing one into preset 0.
static int presetArg() {
  const String i = server.arg("i");
  return i.length() && isDigit(i[0]) ? (int)i.toInt() : -1;
}

static void handlePresets() { sendPresets(); }

static void handlePreset() {
  if (Presets::apply(presetArg())) sendConfig();
  else                             sendError(400, "no such preset");
}

static void handlePresetSave() {
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain")) || !doc["name"].is<const char*>()) return sendError(400, "name");
  const char* err = "";
  const int   id  = Presets::saveCurrent(doc["name"].as<String>(), err);
  if (id < 0) sendError(400, err);
  else        sendPresets(id);
}

static void handlePresetDelete() {
  if (Presets::remove(presetArg())) sendPresets();
  else                              sendError(400, "no such preset");
}

static void handlePresetFavorite() {
  if (Presets::setFavorite(presetArg(), server.arg("on") == "1")) sendPresets();
  else                                                            sendError(400, "no such preset");
}

// ---- Firmware upload. handleUpdateData() gets the file piece by piece while
// the request is still being read, handleUpdate() answers at the end.
static bool updateDone = false;

static void handleUpdateData() {
  HTTPUpload& up = server.upload();
  switch (up.status) {
    case UPLOAD_FILE_START:
      updateDone = false;
      // The header can only be sent by our own page: another site's page would
      // need permission from this server first, which it never gives.
      if (!server.header("X-Guitar").length()) FirmwareUpdate::cancel("header");
      else if (WifiAp::usingDefault())         FirmwareUpdate::cancel("password");
      else                                     FirmwareUpdate::start((size_t)server.arg("size").toInt());
      break;
    case UPLOAD_FILE_WRITE:   FirmwareUpdate::write(up.buf, up.currentSize); break;
    case UPLOAD_FILE_END:     updateDone = FirmwareUpdate::finish();         break;
    case UPLOAD_FILE_ABORTED: FirmwareUpdate::cancel("interrupted");         break;
  }
}

static void handleUpdate() {
  if (updateDone) {
    server.send(200, "application/json", "{\"ok\":true,\"restarting\":true}");
    Restart::schedule();
  } else {
    const char* e = FirmwareUpdate::error();
    sendError(400, *e ? e : "not_firmware");
  }
  updateDone = false;
}

static void handleLeds() {
  String out;
  const uint16_t n = min<uint16_t>(ledCount, ConfigStore::snapshot().ledCount);   // LEDs in use
  out.reserve(n * 10 + 260);
  out += "{\"leds\":[";
  char b[260];
  for (uint16_t i = 0; i < n; i++) {
    snprintf(b, sizeof(b), "%s\"#%02x%02x%02x\"", i ? "," : "", ledBuf[i].r, ledBuf[i].g, ledBuf[i].b);
    out += b;
  }
  const AudioDsp::Snapshot d = AudioDsp::snapshot();
  snprintf(b, sizeof(b),
           "],\"level\":%.3f,\"db\":%.1f,\"gate\":%.1f,\"rise\":%.1f,\"attacks\":%u,\"note\":%d,\"cents\":%.1f,\"conf\":%.2f,\"tuner\":%s,"
           "\"bands\":[%.2f,%.2f,%.2f],\"bpm\":%.1f,\"rev\":%u}",
           d.level, d.db, d.gateDb, d.rise, (unsigned)d.attacks, d.pitchValid ? d.note : -1, d.cents, d.confidence, TunerMode::active() ? "true" : "false",
           d.band[0], d.band[1], d.band[2], tempo->bpm(), (unsigned)ConfigStore::revision());
  out += b;
  server.send(200, "application/json", out);
}

static void handleTuner() {
  TunerMode::setActive(server.arg("on") == "1");
  server.send(200, "application/json", TunerMode::active() ? "{\"tuner\":true}" : "{\"tuner\":false}");
}

static void handleAdc() {
  static uint16_t s[AudioInput::SCOPE_LEN];
  const AudioInput::Stats a = AudioInput::stats();
  const size_t n = AudioInput::scope(s, AudioInput::SCOPE_LEN);

  String out;
  out.reserve(300 + n * 5);
  char b[300];
  snprintf(b, sizeof(b),
           "{\"running\":%s,\"rate\":%.1f,\"dc\":%.4f,\"min\":%.4f,\"max\":%.4f,\"p2p\":%.4f,"
           "\"rms\":%.4f,\"rmsDb\":%.1f,\"clip\":%u,\"out\":%u,\"updated\":%u,"
           "\"zc\":%.1f,\"lo\":%u,\"hi\":%u,\"restarts\":%u,\"s\":[",
           a.running ? "true" : "false", a.sampleRate, a.dcV, a.minV, a.maxV, a.p2pV,
           a.rmsV, a.rmsDb, (unsigned)a.clipped, (unsigned)a.outOfRange, (unsigned)a.updatedAtMs,
           a.zeroCrossHz, a.rawLo, a.rawHi, (unsigned)a.restarts);
  out += b;
  for (size_t i = 0; i < n; i++) {
    if (i) out += ',';
    out += s[i];
  }
  out += "]}";
  server.send(200, "application/json", out);
}

// Test pick: a synthetic hard pick on a random note in the pitch -> position range.
static void handleHit() {
  const Settings s = ConfigStore::snapshot();
  const int midi = (int)random(s.pitchLow, s.pitchHigh + 1);
  TestHit::trigger(midi);
  server.send(200, "application/json", String("{\"midi\":") + midi + "}");
}

static void handleSystem() {
  char b[280];
  snprintf(b, sizeof(b), "{\"reset\":\"%s\",\"abnormal\":%s,\"up\":%lu,\"heap\":%u,\"minHeap\":%u,\"defaultPass\":%s,"
           "\"version\":\"%s\",\"trial\":%s}",
           ResetReason::key(), ResetReason::abnormal() ? "true" : "false",
           (unsigned long)(millis() / 1000UL), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(),
           WifiAp::usingDefault() ? "true" : "false", FW_VERSION, FirmwareUpdate::onTrial() ? "true" : "false");
  server.send(200, "application/json", b);
}

// New Wi-Fi password. The board restarts shortly after the reply is sent.
static void handleWifi() {
  JsonDocument doc;
  const bool parsed = !deserializeJson(doc, server.arg("plain")) && doc["password"].is<const char*>();
  if (parsed && WifiAp::setPassword(doc["password"].as<String>())) {
    server.send(200, "application/json", "{\"ok\":true,\"restarting\":true}");
  } else {
    server.send(400, "application/json", "{\"ok\":false,\"error\":\"password not saved: 8-63 printable ASCII characters\"}");
  }
}

static void handleStartNoiseCalibration() {
  if (!AudioInput::stats().running) {
    server.send(409, "application/json", "{\"ok\":false,\"error\":\"input_unavailable\"}");
    return;
  }
  noiseCalibration = {};
  noiseCalibration.active = true;
  noiseCalibration.startedAt = millis();
  noiseCalibration.lastWindow = AudioInput::stats().updatedAtMs;
  noiseCalibration.noiseDb = -100.0f;
  server.send(202, "application/json", "{\"ok\":true,\"active\":true}");
}

static void handleNoiseCalibrationStatus() {
  JsonDocument doc;
  doc["active"] = noiseCalibration.active;
  doc["done"] = noiseCalibration.done;
  doc["failed"] = noiseCalibration.failed;
  doc["windows"] = noiseCalibration.windows;
  doc["total"] = 8;
  doc["noiseDb"] = noiseCalibration.noiseDb;
  doc["gateDb"] = noiseCalibration.gateDb;
  String body;
  serializeJson(doc, body);
  server.send(200, "application/json", body);
}

static void serviceNoiseCalibration() {
  if (!noiseCalibration.active) return;
  const uint32_t now = millis();
  if ((uint32_t)(now - noiseCalibration.startedAt) > 6000) {
    noiseCalibration.active = false;
    noiseCalibration.failed = true;
    return;
  }

  const AudioInput::Stats a = AudioInput::stats();
  if (!a.running) {
    noiseCalibration.active = false;
    noiseCalibration.failed = true;
    return;
  }
  if (a.updatedAtMs == 0 || a.updatedAtMs == noiseCalibration.lastWindow) return;
  noiseCalibration.lastWindow = a.updatedAtMs;
  if (a.rmsDb > noiseCalibration.noiseDb) noiseCalibration.noiseDb = a.rmsDb;
  if (++noiseCalibration.windows < 8) return;

  const int gate = constrain((int)ceilf(noiseCalibration.noiseDb + 10.0f), -80, -10);
  const Settings current = ConfigStore::snapshot();
  const int full = min(0, max((int)current.fullDb, gate + 6));
  String update = String("{\"autoGate\":false,\"gateDb\":") + gate + ",\"fullDb\":" + full + "}";
  String err;
  if (!ConfigStore::fromJson(update, err)) {
    noiseCalibration.active = false;
    noiseCalibration.failed = true;
    return;
  }
  ConfigStore::requestSave();
  noiseCalibration.gateDb = ConfigStore::snapshot().gateDb;
  noiseCalibration.active = false;
  noiseCalibration.done = true;
}

void webPortalBegin(const CRGB* leds, uint16_t numLeds, const TempoTracker& tempoTracker) {
  tempo    = &tempoTracker;
  ledBuf   = leds;
  ledCount = numLeds;

  server.on("/",           HTTP_GET,  handleRoot);
  server.on("/api/config", HTTP_GET,  handleGetConfig);
  server.on("/api/config", HTTP_POST, handlePostConfig);
  server.on("/api/reset",  HTTP_POST, handleReset);
  server.on("/api/leds",   HTTP_GET,  handleLeds);
  server.on("/api/adc",    HTTP_GET,  handleAdc);
  server.on("/api/system", HTTP_GET,  handleSystem);
  server.on("/api/wifi",   HTTP_POST, handleWifi);
  server.on("/api/hit",    HTTP_POST, handleHit);
  server.on("/api/tuner",  HTTP_POST, handleTuner);
  server.on("/api/calibrate", HTTP_POST, handleStartNoiseCalibration);
  server.on("/api/calibrate", HTTP_GET, handleNoiseCalibrationStatus);
  server.on("/api/presets", HTTP_GET, handlePresets);
  server.on("/api/preset", HTTP_POST, handlePreset);
  server.on("/api/preset/save",   HTTP_POST, handlePresetSave);
  server.on("/api/preset/delete", HTTP_POST, handlePresetDelete);
  server.on("/api/preset/fav",    HTTP_POST, handlePresetFavorite);
  server.on("/api/update", HTTP_POST, handleUpdate, handleUpdateData);
  server.onNotFound(handleRoot);   // any other path shows the UI
  static const char* headers[] = {"X-Guitar"};
  server.collectHeaders(headers, 1);
  server.begin();
}

void webPortalLoop() {
  server.handleClient();
  serviceNoiseCalibration();
}
