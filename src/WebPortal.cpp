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

static WebServer   server(80);
static const CRGB* ledBuf   = nullptr;
static uint16_t    ledCount = 0;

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
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Guitar RGB</title>
<style>
:root{--bg:#0e0f13;--card:#1a1d24;--line:#2a2f3a;--fg:#e7e9ee;--mut:#8a90a0;--acc:#5b8cff}
*{box-sizing:border-box}
body{margin:0 auto;max-width:560px;padding:16px;background:var(--bg);color:var(--fg);font:15px/1.4 system-ui,-apple-system,sans-serif}
.top{display:flex;align-items:center;justify-content:space-between;gap:12px}.lang{display:flex;align-items:center;gap:8px;color:var(--mut);font-size:13px}
h1{font-size:20px;margin:0 0 2px}
.sub{color:var(--mut);margin:0 0 16px;font-size:13px}
.card{background:var(--card);border-radius:12px;padding:6px 16px;margin-bottom:14px}
.card h2{font-size:13px;font-weight:600;color:var(--mut);text-transform:uppercase;letter-spacing:.04em;margin:12px 0 4px}
.row{display:flex;align-items:center;justify-content:space-between;gap:12px;min-height:44px}
.row>span{color:var(--mut)}
input[type=range]{flex:1;max-width:60%;accent-color:var(--acc)}
select{font:inherit;background:#11141b;color:var(--fg);border:1px solid var(--line);border-radius:8px;padding:8px}
input[type=text]{flex:1;min-width:0;font:inherit;background:#11141b;color:var(--fg);border:1px solid var(--line);border-radius:8px;padding:8px}
input[type=color]{width:44px;height:32px;border:1px solid var(--line);border-radius:6px;background:none;padding:2px}
.notes{display:grid;grid-template-columns:repeat(6,1fr);gap:10px;padding:8px 0 14px}
.note{display:flex;flex-direction:column;align-items:center;gap:4px;font-size:12px;color:var(--mut)}
.note input{width:100%}
.strip{display:flex;gap:4px;justify-content:space-between;padding:6px 0 14px}
.strip b{flex:1;max-width:22px;aspect-ratio:1;border-radius:50%;background:#000;border:1px solid var(--line)}
.btns{display:flex;gap:10px}
button{flex:1;font:inherit;border:0;border-radius:10px;padding:12px;cursor:pointer;background:var(--acc);color:#fff}
button.ghost{background:transparent;border:1px solid var(--line);color:var(--fg)}
.row button{flex:none;padding:8px 18px}
.hint{font-size:12px;color:var(--mut);margin:0 0 12px}
#desc{min-height:2.8em}
.sw{position:relative;width:46px;height:26px;flex:none}
.sw input{opacity:0;width:0;height:0}
.sw i{position:absolute;inset:0;background:var(--line);border-radius:13px;transition:.2s}
.sw i:before{content:"";position:absolute;width:20px;height:20px;left:3px;top:3px;background:#fff;border-radius:50%;transition:.2s}
.sw input:checked+i{background:var(--acc)}
.sw input:checked+i:before{transform:translateX(20px)}
details.card>summary{display:flex;justify-content:space-between;align-items:center;cursor:pointer;list-style:none}
details.card>summary::-webkit-details-marker{display:none}
details.card>summary::after{content:"\25B8";color:var(--mut)}
details.card[open]>summary::after{content:"\25BE"}
canvas{display:block;width:100%;height:140px;background:#0b0c10;border-radius:8px;margin:6px 0}
.chip{font-size:12px;font-weight:600;padding:3px 10px;border-radius:999px;background:var(--line)}
.chip.ok{background:#1f5f3a}.chip.bad{background:#7a2530}.chip.info{background:#2c3f7a}
.meter{flex:1;position:relative;height:12px;background:#0b0c10;border-radius:6px;overflow:hidden}
.meter i{position:absolute;left:0;top:0;bottom:0;width:0;background:linear-gradient(90deg,#1f9d55,#e3b341 70%,#d1453b);transition:width .1s}
.dot{width:12px;height:12px;border-radius:50%;background:var(--line);flex:none;transition:background .15s}
.dot.on{background:#fff;box-shadow:0 0 10px #fff}
.row small{color:var(--fg);margin-left:8px}
.row.dim{opacity:.35}
.presets{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;padding:6px 0 14px}
.presets button{padding:10px 4px;font-size:13px;background:#232836;border:1px solid var(--line)}
.presets button.on{background:var(--acc);border-color:var(--acc)}
.tuner{display:flex;flex-direction:column;align-items:center;padding:4px 0 14px}
.tnote{font-size:44px;font-weight:700;line-height:1.1;min-height:1.1em}
.tcents{font-size:14px;color:var(--mut);min-height:1.4em}
.tscale{position:relative;width:100%;height:18px;margin-top:6px;border-radius:9px;background:linear-gradient(90deg,#7a2530,#8a6a1a 35%,#1f5f3a 47%,#1f5f3a 53%,#8a6a1a 65%,#7a2530)}
.tscale b{position:absolute;top:-3px;width:4px;height:24px;margin-left:-2px;border-radius:2px;background:#fff;left:50%;transition:left .12s;display:none}
.tnote.in{color:#3ddc84}
@media (max-width:420px){.notes{grid-template-columns:repeat(4,1fr)}}
</style></head><body>
<div class="top"><h1>Guitar RGB</h1><label class="lang"><span data-i18n="language">Language</span><select id="language" aria-label="Language"><option value="en">English</option><option value="tr">Türkçe</option></select></label></div>
<p class="sub"><span id="ledN">16</span> &times; WS2812B &middot; <span id="stat" data-i18n="connecting">connecting&hellip;</span></p>

<div class="card">
  <h2 data-i18n="live">Live</h2>
  <div class="strip" id="strip"></div>
  <div class="row"><span data-i18n="testPickHint">Try audio effects without a guitar</span><button id="hit" class="ghost" data-i18n="testPick">Test pick</button></div>
</div>

<div class="card">
  <h2 data-i18n="tuner">Tuner</h2>
  <div class="row"><span data-i18n="tunerOnLeds">Tuner on the LEDs</span><label class="sw"><input type="checkbox" id="tunerOn" data-local><i></i></label></div>
  <div class="tuner" id="tunerView" hidden>
    <div class="tnote" id="tNote">&ndash;</div>
    <div class="tcents" id="tCents">&nbsp;</div>
    <div class="tscale"><b id="tNeedle"></b></div>
  </div>
  <p class="hint" data-i18n="tunerHint">In tune: the two center LEDs turn green.</p>
</div>

<div class="card">
  <h2 data-i18n="presets">Presets</h2>
  <div class="presets" id="presets"></div>
</div>

<details class="card" id="inputCard">
  <summary><h2 data-i18n="guitarInput">Guitar input ()rawhtml" AUDIO_INPUT_PIN_LABEL R"rawhtml()</h2></summary>
  <canvas id="scope"></canvas>
  <p class="hint" id="adcStat" data-i18n="waitingSamples">Waiting for samples&hellip;</p>
  <div class="row"><span data-i18n="status">Status</span><b class="chip" id="adcState">&ndash;</b></div>
  <div class="row"><span data-i18n="zoomSignal">Zoom to signal</span><label class="sw"><input type="checkbox" id="zoom" data-local checked><i></i></label></div>
</details>

<details class="card" id="sysCard">
  <summary><h2 data-i18n="system">System</h2></summary>
  <div class="row"><span data-i18n="lastReset">Last restart</span><b class="chip" id="sysReset">&ndash;</b></div>
  <div class="row"><span data-i18n="uptime">Uptime</span><b id="sysUp">&ndash;</b></div>
  <div class="row"><span data-i18n="freeMemory">Free memory</span><b id="sysHeap">&ndash;</b></div>
  <p class="hint" data-i18n="resetHint">Red: the last restart was not normal.</p>
</details>

<details class="card" id="wifiCard">
  <summary><h2 data-i18n="wifiPass">Wi-Fi password</h2></summary>
  <p class="hint" id="wifiDefault" data-i18n="wifiDefault" hidden>The default password is still in use.</p>
  <div class="row"><input type="text" id="wifiNew" data-local minlength="8" maxlength="63" autocomplete="off" autocapitalize="none" autocorrect="off" spellcheck="false" aria-label="New password"><button id="wifiSet" data-i18n="change">Change</button></div>
  <p class="hint" data-i18n="wifiHint">8-63 characters.</p>
  <p class="hint" id="wifiStatus"></p>
</details>

<div class="card">
  <h2 data-i18n="output">Output</h2>
  <div class="row"><span data-i18n="power">Power</span><label class="sw"><input type="checkbox" id="power"><i></i></label></div>
  <div class="row"><span data-i18n="brightness">Brightness</span><input type="range" id="brightness" min="0" max="255"></div>
  <div class="row"><span><span data-i18n="ledMaxMa">Current limit</span><small id="ledMaxMaV"></small></span><input type="range" id="ledMaxMa" min="100" max="1000" step="50"></div>
  <p class="hint" data-i18n="ledMaxMaHint">Set it below what the LED power supply can deliver.</p>
  <div class="row"><span data-i18n="ledCount">LED count</span>
    <select id="ledCount"><option value="8">8</option><option value="10">10</option><option value="16">16</option></select></div>
  <div class="row"><span data-i18n="effect">Effect</span>
    <select id="mode">
      <optgroup label="Ambient" data-i18n-label="ambient">
        <option value="0" data-i18n="staticColorMode">Static color</option>
        <option value="1" data-i18n="rainbow">Rainbow</option>
        <option value="2" data-i18n="breathing">Breathing</option>
        <option value="9" data-i18n="twinkle">Twinkle</option>
        <option value="10" data-i18n="scanner">Scanner</option>
        <option value="11" data-i18n="ocean">Ocean</option>
        <option value="12" data-i18n="lava">Lava</option>
        <option value="20" data-i18n="police">Police lights</option>
        <option value="21" data-i18n="aurora">Northern lights</option>
      </optgroup>
      <optgroup label="Whole strip (audio)" data-i18n-label="wholeAudio">
        <option value="3" data-i18n="vuMeter">VU meter</option>
        <option value="4" data-i18n="pitchColor">Pitch color</option>
        <option value="15" data-i18n="centerVu">Center VU</option>
        <option value="13" data-i18n="peakFlash">Peak flash</option>
        <option value="14" data-i18n="sustain">Sustain</option>
        <option value="16" data-i18n="fire">Fire</option>
        <option value="22" data-i18n="pulse">Pulse</option>
        <option value="23" data-i18n="peakHoldVu">Peak hold VU</option>
      </optgroup>
      <optgroup label="Moving along strip (audio)" data-i18n-label="movingAudio">
        <option value="5" data-i18n="pitchPosition">Pitch position</option>
        <option value="6" data-i18n="pitchDirection">Pitch direction</option>
        <option value="7" data-i18n="noteFlow">Note flow</option>
        <option value="8" data-i18n="ripple">Ripple</option>
        <option value="17" data-i18n="sparkle">Sparkle</option>
        <option value="18" data-i18n="comet">Comet</option>
        <option value="19" data-i18n="stepChase">Step chase</option>
        <option value="24" data-i18n="centerBurst">Center burst</option>
        <option value="25" data-i18n="noteRain">Note rain</option>
      </optgroup>
    </select></div>
  <p class="hint" id="desc"></p>
  <div class="row"><span data-i18n="speed">Speed</span><input type="range" id="speed" min="1" max="100"></div>
  <div class="row"><span data-i18n="trail">Trail</span><input type="range" id="trail" min="1" max="100"></div>
  <div class="row"><span data-i18n="staticColor">Static color</span><input type="color" id="staticColor"></div>
</div>

<div class="card">
  <h2 data-i18n="noteColor">Note &rarr; color</h2>
  <p class="hint" data-i18n="noteColorHint">One color per note name, any octave. Used by every audio effect.</p>
  <div class="notes" id="notes"></div>
</div>

<div class="card">
  <h2 data-i18n="pitchPositionTitle">Pitch &rarr; position</h2>
  <p class="hint" data-i18n="pitchRangeHint">Which notes land at each end of the strip. Used by Pitch position and Ripple.</p>
  <div class="row"><span data-i18n="lowestNote">Lowest note</span><select id="pitchLow"></select></div>
  <div class="row"><span data-i18n="highestNote">Highest note</span><select id="pitchHigh"></select></div>
  <div class="row"><span data-i18n="reverseDirection">Reverse direction</span><label class="sw"><input type="checkbox" id="reverse"><i></i></label></div>
</div>

<div class="card">
  <h2 data-i18n="audio">Audio</h2>
  <div class="row"><span data-i18n="level">Level</span><div class="meter"><i id="meter"></i></div><b class="dot" id="attackDot" title="attack"></b></div>
  <div class="row"><span data-i18n="pitch">Pitch</span><b id="pitchNow">&ndash;</b></div>
  <p class="hint" id="audioStat">&ndash;</p>
  <div class="row"><span data-i18n="calibrateNoise">Noise floor calibration</span><button id="calibrate" data-i18n="calibrate">Calibrate</button></div>
  <p class="hint" data-i18n="calibrationHint">Mute the strings and calibrate in a quiet room.</p>
  <p class="hint" id="calibrationStatus"></p>
  <div class="row"><span data-i18n="autoGate">Automatic noise gate</span><label class="sw"><input type="checkbox" id="autoGate"><i></i></label></div>
  <div class="row"><span><span data-i18n="noiseGate">Noise gate</span><small id="gateDbV"></small></span><input type="range" id="gateDb" min="-80" max="-10"></div>
  <div class="row"><span><span data-i18n="fullScale">Full scale</span><small id="fullDbV"></small></span><input type="range" id="fullDb" min="-40" max="0"></div>
  <div class="row"><span><span data-i18n="release">Release</span><small id="releaseMsV"></small></span><input type="range" id="releaseMs" min="20" max="1000" step="10"></div>
  <div class="row"><span><span data-i18n="attackThreshold">Attack threshold</span><small id="attackDbV"></small></span><input type="range" id="attackDb" min="2" max="30"></div>
  <div class="row"><span><span data-i18n="pitchConfidence">Pitch confidence</span><small id="pitchConfV"></small></span><input type="range" id="pitchConf" min="50" max="99"></div>
  <p class="hint" data-i18n="audioHint">Noise gate: anything quieter counts as silence. Full scale: this loud lights every LED. Release: how fast the level falls. Attack threshold: how sharp a jump counts as a pick; lower is more sensitive. Pitch confidence: how clean a note must be before its pitch is used; lower accepts messier notes.</p>
</div>

<div class="btns">
  <button class="ghost" id="reset" data-i18n="resetDefaults">Reset defaults</button>
  <button id="save" data-i18n="applyNow">Apply now</button>
</div>

<script>
const I18N={
 en:{wifiPass:"Wi-Fi password",wifiNew:"New password",change:"Change",wifiDefault:"The default password is still in use. It is published with the project, so anyone nearby could control the LEDs.",wifiHint:"8-63 characters, no accented letters. The board restarts and every device has to join GuitarRGB again with the new password. If you forget it, send wifi reset over USB serial.",wifiConfirm:"Change the Wi-Fi password to this and restart the board?",wifiInvalid:"Use 8-63 characters, no accented letters.",wifiSaved:"Saved. Join the GuitarRGB network again with the new password, then reload this page.",wifiFailed:"Password not changed; try again.",ledMaxMa:"Current limit",ledMaxMaHint:"Bright frames are dimmed to stay under this estimated LED current. Set it below what the LED power supply can deliver; the ESP32 itself is not included.",adcRestarts:"ADC restarts",system:"System",lastReset:"Last restart",uptime:"Uptime",freeMemory:"Free memory",lowest:"lowest",resetHint:"Red means the last restart was not normal: a crash, the watchdog (the firmware stopped responding) or a supply dip (brownout), often the LED power supply at high brightness.",rst_poweron:"power on",rst_sw:"software / upload",rst_ext:"external reset",rst_panic:"crash",rst_int_wdt:"watchdog (interrupt)",rst_task_wdt:"watchdog (stuck task)",rst_wdt:"watchdog",rst_brownout:"supply dip (brownout)",rst_deepsleep:"wake from sleep",rst_sdio:"SDIO",rst_usb:"USB reset (upload)",rst_unknown:"unknown",language:"Language",tuner:"Tuner",tunerOnLeds:"Tuner on the LEDs",playSingleNote:"Play a single note",inTune:"In tune",sharp:"sharp",flat:"flat",tunerHint:"In tune: the two center LEDs turn green.",connecting:"connecting…",live:"Live",presets:"Presets",guitarInput:"Guitar input ()rawhtml" AUDIO_INPUT_PIN_LABEL R"rawhtml()",waitingSamples:"Waiting for samples…",status:"Status",zoomSignal:"Zoom to signal",output:"Output",power:"Power",brightness:"Brightness",ledCount:"LED count",effect:"Effect",ambient:"Ambient",wholeAudio:"Whole strip (audio)",movingAudio:"Moving along strip (audio)",staticColorMode:"Static color",rainbow:"Rainbow",breathing:"Breathing",twinkle:"Twinkle",scanner:"Scanner",ocean:"Ocean",lava:"Lava",vuMeter:"VU meter",pitchColor:"Pitch color",centerVu:"Center VU",peakFlash:"Peak flash",sustain:"Sustain",fire:"Fire",pitchPosition:"Pitch position",pitchDirection:"Pitch direction",noteFlow:"Note flow",ripple:"Ripple",sparkle:"Sparkle",comet:"Comet",stepChase:"Step chase",police:"Police lights",aurora:"Northern lights",pulse:"Pulse",peakHoldVu:"Peak hold VU",centerBurst:"Center burst",noteRain:"Note rain",speed:"Speed",trail:"Trail",staticColor:"Static color",noteColor:"Note → color",noteColorHint:"One color per note name, any octave. Used by every audio effect.",pitchPositionTitle:"Pitch → position",pitchRangeHint:"Which notes land at each end of the strip. Used by Pitch position and Ripple.",lowestNote:"Lowest note",highestNote:"Highest note",reverseDirection:"Reverse direction",audio:"Audio",level:"Level",pitch:"Pitch",noiseGate:"Noise gate",calibrateNoise:"Noise floor calibration",calibrate:"Calibrate",testPick:"Test pick",testPickHint:"Try audio effects without a guitar",autoGate:"Automatic noise gate",auto:"auto",calibrationHint:"Mute the strings and calibrate in a quiet room. Calibrating switches the noise gate to manual.",calibrating:"Measuring noise",calibrationDone:"Calibration complete",calibrationFailed:"Calibration failed; check the input and try again.",fullScale:"Full scale",release:"Release",attackThreshold:"Attack threshold",pitchConfidence:"Pitch confidence",audioHint:"Automatic noise gate: the gate follows the measured noise by itself, a few dB above it. Noise gate: anything quieter counts as silence; moving it switches to manual. Full scale: this loud lights every LED. Release: how fast the level falls. Attack threshold: how sharp a jump counts as a pick; lower is more sensitive. Pitch confidence: how clean a note must be before its pitch is used; lower accepts messier notes.",resetDefaults:"Reset defaults",applyNow:"Apply now",connected:"connected",applied:"applied",connectionFailed:"connection failed",offline:"offline",defaultsRestored:"defaults restored",waiting:"Waiting for samples…",dc:"DC",pp:"p-p",rms:"RMS",rate:"sample rate",crossings:"crossings/s",adcNotRunning:"ADC not running",clipping:"ADC rail",adcRail:"near ADC rail",outOfRange:"Outside accurate range",biasOff:"Input bias not detected (~1.65 V expected)",noSignal:"No signal",noiseGateConfirm:"Reset all LED settings to defaults?",preset:"Preset",attack:"attack",onset:"onset",attacks:"attacks",leds:"LEDs"},
 tr:{wifiPass:"Wi-Fi şifresi",wifiNew:"Yeni şifre",change:"Değiştir",wifiDefault:"Hâlâ varsayılan şifre kullanılıyor. Bu şifre projeyle birlikte yayımlandığı için yakındaki biri LED'leri kontrol edebilir.",wifiHint:"8-63 karakter, Türkçe harf kullanmayın. Kart yeniden başlar ve tüm cihazların GuitarRGB ağına yeni şifreyle tekrar bağlanması gerekir. Unutursanız USB seri bağlantısından wifi reset gönderin.",wifiConfirm:"Wi-Fi şifresi bununla değiştirilip kart yeniden başlatılsın mı?",wifiInvalid:"8-63 karakter girin, Türkçe harf kullanmayın.",wifiSaved:"Kaydedildi. GuitarRGB ağına yeni şifreyle tekrar bağlanıp sayfayı yenileyin.",wifiFailed:"Şifre değiştirilemedi; tekrar deneyin.",ledMaxMa:"Akım sınırı",ledMaxMaHint:"Çok parlak kareler, tahmini LED akımı bu sınırı aşmasın diye kısılır. LED güç kaynağının verebildiğinden düşük seçin; ESP32'nin kendi tüketimi dahil değildir.",adcRestarts:"ADC yeniden başlatma",system:"Sistem",lastReset:"Son yeniden başlama",uptime:"Çalışma süresi",freeMemory:"Boş bellek",lowest:"en az",resetHint:"Kırmızı, son yeniden başlamanın normal olmadığını gösterir: çökme, watchdog (yazılım yanıt vermeyi kesti) ya da besleme düşmesi (brownout); bu çoğu zaman yüksek parlaklıkta LED güç kaynağından olur.",rst_poweron:"güç verildi",rst_sw:"yazılım / yükleme",rst_ext:"harici reset",rst_panic:"çökme",rst_int_wdt:"watchdog (kesme)",rst_task_wdt:"watchdog (takılan görev)",rst_wdt:"watchdog",rst_brownout:"besleme düşmesi (brownout)",rst_deepsleep:"uykudan uyanma",rst_sdio:"SDIO",rst_usb:"USB ile (yükleme)",rst_unknown:"bilinmiyor",language:"Dil",tuner:"Akort aleti",tunerOnLeds:"LED’lerde akort göstergesi",playSingleNote:"Tek bir tel çalın",inTune:"Akortta",sharp:"tiz",flat:"pes",tunerHint:"Akort yakalandığında ortadaki iki LED yeşil yanar.",connecting:"bağlanıyor…",live:"Canlı",presets:"Hazır ayarlar",guitarInput:"Gitar girişi ()rawhtml" AUDIO_INPUT_PIN_LABEL R"rawhtml()",waitingSamples:"Örnekler bekleniyor…",status:"Durum",zoomSignal:"Sinyale yakınlaştır",output:"Çıkış",power:"Güç",brightness:"Parlaklık",ledCount:"LED sayısı",effect:"Efekt",ambient:"Ortam",wholeAudio:"Tüm şerit (ses)",movingAudio:"Şerit boyunca hareket (ses)",staticColorMode:"Sabit renk",rainbow:"Gökkuşağı",breathing:"Nefes alma",twinkle:"Yıldız parıltısı",scanner:"Tarayıcı",ocean:"Okyanus",lava:"Lav",vuMeter:"VU seviyesi",pitchColor:"Nota rengi",centerVu:"Ortadan VU",peakFlash:"Tepe flaşı",sustain:"Sürdürme",fire:"Ateş",pitchPosition:"Nota konumu",pitchDirection:"Nota yönü",noteFlow:"Nota akışı",ripple:"Dalga",sparkle:"Kıvılcım",comet:"Kuyruklu yıldız",stepChase:"Adımlı takip",police:"Polis ışığı",aurora:"Kuzey ışıkları",pulse:"Nabız",peakHoldVu:"Tepe tutmalı VU",centerBurst:"Ortadan patlama",noteRain:"Nota yağmuru",speed:"Hız",trail:"İz",staticColor:"Sabit renk",noteColor:"Nota → renk",noteColorHint:"Her nota adı için bir renk; oktavdan bağımsızdır. Tüm ses efektlerinde kullanılır.",pitchPositionTitle:"Nota → konum",pitchRangeHint:"Şeridin başında ve sonunda hangi notaların olacağını seçin. Nota konumu ve Dalga efektlerinde kullanılır.",lowestNote:"En düşük nota",highestNote:"En yüksek nota",reverseDirection:"Yönü ters çevir",audio:"Ses",level:"Seviye",pitch:"Nota",noiseGate:"Gürültü eşiği",calibrateNoise:"Gürültü tabanını kalibre et",calibrate:"Kalibre et",testPick:"Deneme vuruşu",testPickHint:"Ses efektlerini gitarsız dene",autoGate:"Otomatik gürültü eşiği",auto:"otomatik",calibrationHint:"Tellere dokunmayın ve sessiz bir ortamda kalibrasyon yapın. Kalibrasyon gürültü eşiğini elle ayara geçirir.",calibrating:"Gürültü ölçülüyor",calibrationDone:"Kalibrasyon tamamlandı",calibrationFailed:"Kalibrasyon başarısız; girişi kontrol edip tekrar deneyin.",fullScale:"Tam seviye",release:"Sönümleme",attackThreshold:"Vuruş eşiği",pitchConfidence:"Nota güveni",audioHint:"Otomatik gürültü eşiği, eşiği ölçülen gürültünün birkaç dB üstünde kendiliğinden tutar. Gürültü eşiğinin altı sessizlik sayılır; eşiği elle kaydırmak otomatiği kapatır. Tam seviye, tüm LED'leri yakacak ses düzeyidir. Sönümleme, seviye düşünce LED'lerin ne kadar hızlı söneceğini belirler. Vuruş eşiği düşerse algılama hassaslaşır. Nota güveni düşerse daha bozuk sinyallerin notası da kabul edilir.",resetDefaults:"Varsayılanları sıfırla",applyNow:"Uygula",connected:"bağlandı",applied:"uygulandı",connectionFailed:"bağlantı kurulamadı",offline:"çevrimdışı",defaultsRestored:"varsayılanlar yüklendi",waiting:"Örnekler bekleniyor…",dc:"DC",pp:"tepeden tepeye",rms:"RMS",rate:"örnekleme",crossings:"geçiş/s",adcNotRunning:"ADC çalışmıyor",clipping:"ADC sınırında",adcRail:"ADC sınırına yakın",outOfRange:"Hassas ölçüm aralığı dışında",biasOff:"Bias görünmüyor (beklenen ~1,65 V)",noSignal:"Sinyal yok",noiseGateConfirm:"Tüm LED ayarları varsayılanlara sıfırlansın mı?",preset:"Hazır ayar",attack:"vuruş",onset:"atak",attacks:"vuruş",leds:"LED'ler"}
};
const PRESET_NAMES={en:["Classic VU","Rainbow notes","Melody trail","Slide","Blues","Stage","Metal","Chill","Party","Campfire","Night ocean","Strobe","Fireworks","Rhythm","Starry night","Police","Northern lights","Heartbeat","Peak meter","Explosion","Rain","Ice comet","Sunset","Lava lamp"],tr:["Klasik VU","Gökkuşağı notaları","Melodi izi","Kaydırma","Blues","Sahne","Metal","Sakin","Parti","Kamp ateşi","Gece okyanusu","Stroboskop","Havai fişek","Ritim","Yıldızlı gece","Polis","Kuzey ışıkları","Kalp atışı","Tepe göstergesi","Patlama","Yağmur","Buz kuyruklu yıldızı","Gün batımı","Lav lambası"]};
const DESC={
 en:["One color on every LED.","Rainbow scrolling along the strip.","Static color slowly fading in and out.","Number of lit LEDs follows how hard you play.","Whole strip switches to the color of the current note.","A dot sits where the note falls between the lowest and highest note, leaving a trail as you move.","Bands travel up the strip as pitch rises and down as it falls. Holds still on a steady note.","Each note's color enters at one end and scrolls along, showing what you just played.","Each pick sends pulses outward from the note's position.","Random LEDs light in the static color and fade, like stars. Speed: how many. Trail: how long they glow.","One dot in the static color sweeps end to end with a fading tail.","Blues and greens drifting slowly along the strip.","Reds and oranges drifting slowly along the strip.","VU meter, plus a white flash on every pick.","Whole strip in the note color: bright on a pick, follows the ringing note, then fades. Trail: fade time.","Level bar grows from the middle out to both ends.","Flames rise from the start of the strip; playing and picks feed the fire. Trail: flame height.","Each pick lights random LEDs in the note color; harder picks, more sparks.","Each pick launches a comet in the note color; harder picks fly faster.","A block of 4 LEDs steps along the strip on every pick.","Strip halves flash red and blue in turn, two quick flashes each, like a police light.","Greens, teals and violets drift along the strip like the northern lights.","Each pick makes the strip beat like a heart in the note color. When you stop playing it keeps a slow, dim heartbeat in the static color.","Level bar in the note color with a white dot that holds the peak for a moment, then falls back.","Each pick bursts out from the middle toward both ends, further for harder picks.","Each pick drops a raindrop in the note color from the far end; it falls faster and faster and splashes at the start of the strip."],
 tr:["Tüm LED'lerde tek renk.","Gökkuşağı şerit boyunca akar.","Sabit renk yavaşça yanıp söner.","Yanan LED sayısı çalma şiddetini gösterir.","Tüm şerit çalınan notanın rengine döner.","Nota, en düşük ve en yüksek nota arasındaki konumunda bir nokta olarak görünür ve hareket ettikçe iz bırakır.","Nota yükseldikçe ışık bantları şeritte yukarı, alçaldıkça aşağı gider; nota sabitken durur.","Her notanın rengi şeridin bir ucundan girip ilerler; çaldığınız notaları gösterir.","Her tel çekişinde nota konumundan dışarı dalgalar yayılır.","Rastgele LED'ler yıldızlar gibi sabit renkte yanıp söner. Hız: yıldız sayısı. İz: parıltı süresi.","Sabit renkte bir nokta, soluk bir iz bırakarak şeridin başından sonuna tarar.","Mavi ve yeşiller şerit boyunca yavaşça akar.","Kırmızı ve turuncular şerit boyunca yavaşça akar.","VU seviyesi ve her tel çekişinde beyaz flaş.","Tüm şerit nota renginde parlar, çalınan notayı takip eder ve söner. İz ayarı sönme süresidir.","Seviye çubuğu ortadan iki uca doğru büyür.","Şeridin başında alevler yükselir; çalma ve tel çekişleri ateşi besler. İz ayarı alev yüksekliğidir.","Her tel çekişi nota renginde rastgele kıvılcımlar üretir; sert çekiş daha çok kıvılcım verir.","Her tel çekişi nota renginde bir kuyruklu yıldız başlatır; sert çekiş daha hızlı uçurur.","Dört LED'lik bir blok her tel çekişinde şerit boyunca ilerler.","Şeridin iki yarısı sırayla kırmızı ve mavi çakar; her tarafta iki kısa çakma, polis ışığı gibi.","Yeşil, turkuaz ve mor tonlar kuzey ışıkları gibi şerit boyunca süzülür.","Her tel çekişinde şerit nota renginde kalp gibi atar. Çalmayı bırakınca sabit renkte yavaş ve sönük bir nabız devam eder.","Nota renginde seviye çubuğu; beyaz nokta tepe seviyesinde bir süre durur, sonra geri düşer.","Her tel çekişi ortadan iki uca doğru patlar; sert çekişte daha uzağa ulaşır.","Her tel çekişi şeridin uzak ucundan nota renginde bir damla bırakır; damla hızlanarak düşer ve şeridin başında sıçrar."]
};
let language=localStorage.getItem("guitarRgbLanguage")||(navigator.language.toLowerCase().startsWith("tr")?"tr":"en");
if(language!=="tr"&&language!=="en")language="en";
const t=k=>I18N[language][k]||I18N.en[k]||k;
function applyLanguage(){
  document.documentElement.lang=language;
  document.querySelectorAll("[data-i18n]").forEach(el=>{const k=el.dataset.i18n;if(I18N[language][k])el.textContent=t(k);});
  document.querySelectorAll("[data-i18n-label]").forEach(el=>{el.label=t(el.dataset.i18nLabel);});
  $("language").value=language;
  $("language").setAttribute("aria-label",t("language"));
  $("attackDot").title=t("attack");
  $("wifiNew").setAttribute("aria-label",t("wifiNew"));
  $("wifiNew").placeholder=t("wifiNew");
  const statusText=$("stat").textContent;
  const stateKey=["connecting","connected","applied","connectionFailed","offline","defaultsRestored"].find(k=>statusText===I18N.en[k]||statusText===I18N.tr[k]);
  if(stateKey)$("stat").textContent=t(stateKey);
  const presetPrefix=[I18N.en.preset+": ",I18N.tr.preset+": "].find(prefix=>statusText.startsWith(prefix));
  if(presetPrefix){const i=PRESET_NAMES.en.indexOf(statusText.slice(presetPrefix.length));if(i>=0)$("stat").textContent=t("preset")+": "+PRESET_NAMES[language][i];}
  const error=statusText.match(/^(?:error |Hata )(\d+)$/);
  if(error)$("stat").textContent=(language==="tr"?"Hata ":"error ")+error[1];
  document.querySelectorAll("#presets button").forEach((b,i)=>b.textContent=PRESET_NAMES[language][i]||b.textContent);
  desc();
  drawSys();
}
const NOTES=["C","C#","D","D#","E","F","F#","G","G#","A","A#","B"];
const USES=["c","s","sc","","","t","st","st","st","stc","stc","s","s","","tc","","t","tc","stc","tc","s","s","stc","sc","stc","stc"];
// Which of Speed (s), Trail (t) and Static color (c) each effect uses, by effect number.
const $=id=>document.getElementById(id);
const name=m=>NOTES[m%12]+(Math.floor(m/12)-1);
const heldUntil={};
let liveGate=null;   // gate in use, from /api/leds (shown in auto mode)
const hold=id=>heldUntil[id]=Date.now()+800;
const held=id=>(heldUntil[id]||0)>Date.now();

function showTuner(d){
  if(!held("tunerOn"))$("tunerOn").checked=!!d.tuner;
  $("tunerView").hidden=!d.tuner;
  if(!d.tuner)return;
  const note=$("tNote"),cents=$("tCents"),needle=$("tNeedle");
  if(d.note<0){
    note.textContent="–";note.classList.remove("in");
    cents.textContent=t("playSingleNote");needle.style.display="none";return;
  }
  const offset=Math.max(-50,Math.min(50,d.cents));
  const inTune=Math.abs(d.cents)<=3;
  note.textContent=name(d.note);note.classList.toggle("in",inTune);
  cents.textContent=inTune?t("inTune"):`${d.cents>0?"+":""}${Math.round(d.cents)} cents · ${d.cents>0?t("sharp"):t("flat")}`;
  needle.style.display="block";needle.style.left=(50+offset)+"%";
}
const range=(a,b)=>{let s="";for(let m=a;m<=b;m++)s+=`<option value="${m}">${name(m)}</option>`;return s;};
let timer=null;

$("strip").innerHTML="<b></b>".repeat(16);
$("notes").innerHTML=NOTES.map((n,i)=>`<label class="note"><input type="color" data-note="${i}">${n}</label>`).join("");
$("pitchLow").innerHTML=range(28,95);
$("pitchHigh").innerHTML=range(29,96);
// Effect description, and dim the rows the effect ignores.
function desc(){
  const m=+$("mode").value, u=USES[m]||"";
  $("desc").textContent=DESC[language][m]||"";
  $("speed").closest(".row").classList.toggle("dim",!u.includes("s"));
  $("trail").closest(".row").classList.toggle("dim",!u.includes("t"));
  $("staticColor").closest(".row").classList.toggle("dim",!u.includes("c"));
}

function fill(c){
  const lc=$("ledCount");   // a count set over serial may not be in the list
  if(![...lc.options].some(o=>+o.value===c.ledCount))lc.add(new Option(c.ledCount,c.ledCount));
  lc.value=c.ledCount;
  $("ledN").textContent=c.ledCount;
  $("power").checked=c.power;
  $("brightness").value=c.brightness;
  $("ledMaxMa").value=c.ledMaxMa;
  $("mode").value=c.mode;
  $("speed").value=c.speed;
  $("trail").value=c.trail;
  $("staticColor").value=c.staticColor;
  document.querySelectorAll("[data-note]").forEach(el=>el.value=c.noteColors[+el.dataset.note]);
  $("pitchLow").value=c.pitchLow;
  $("pitchHigh").value=c.pitchHigh;
  $("reverse").checked=c.reverse;
  $("autoGate").checked=c.autoGate;
  $("gateDb").value=c.gateDb;
  $("fullDb").value=c.fullDb;
  $("releaseMs").value=c.releaseMs;
  $("attackDb").value=c.attackDb;
  $("pitchConf").value=c.pitchConf;
  desc();
  labels();
}

function labels(){
  $("gateDbV").textContent=$("autoGate").checked&&liveGate!==null
    ?`${Math.round(liveGate)} dB · ${t("auto")}`:$("gateDb").value+" dB";
  $("gateDb").closest(".row").classList.toggle("dim",$("autoGate").checked);
  $("ledMaxMaV").textContent=$("ledMaxMa").value+" mA";
  $("fullDbV").textContent=$("fullDb").value+" dB";
  $("releaseMsV").textContent=$("releaseMs").value+" ms";
  $("attackDbV").textContent=$("attackDb").value+" dB";
  $("pitchConfV").textContent=$("pitchConf").value+" %";
}

function collect(){
  return {
    ledCount:+$("ledCount").value,
    power:$("power").checked, brightness:+$("brightness").value, ledMaxMa:+$("ledMaxMa").value, mode:+$("mode").value,
    speed:+$("speed").value, trail:+$("trail").value, staticColor:$("staticColor").value,
    noteColors:[...document.querySelectorAll("[data-note]")].map(el=>el.value),
    pitchLow:+$("pitchLow").value, pitchHigh:+$("pitchHigh").value, reverse:$("reverse").checked,
    autoGate:$("autoGate").checked, gateDb:+$("gateDb").value, fullDb:+$("fullDb").value,
    releaseMs:+$("releaseMs").value, attackDb:+$("attackDb").value, pitchConf:+$("pitchConf").value,
  };
}

function status(t){$("stat").textContent=t;}

async function send(){
  try{
    const r=await fetch("/api/config",{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify(collect())});
    status(r.ok?t("applied"):(language==="tr"?"Hata ":"error ")+r.status);
  }catch(e){status(t("offline"));}
}
function queue(){clearTimeout(timer);timer=setTimeout(send,120);}

// Keep highest note above lowest note.
function fixRange(t){
  const lo=$("pitchLow"),hi=$("pitchHigh");
  if(+hi.value>+lo.value)return;
  if(t===hi)lo.value=Math.max(28,+hi.value-1);else hi.value=Math.min(96,+lo.value+1);
}

// Keep full scale at least 6 dB above the noise gate.
function fixDb(t){
  const g=$("gateDb"),f=$("fullDb");
  if(+f.value>=+g.value+6)return;
  if(t===f)g.value=Math.max(-80,+f.value-6);else f.value=Math.min(0,+g.value+6);
}

function onEdit(e){
  if(e.target.id==="language")return;
  if(e.target.dataset&&"local" in e.target.dataset)return;   // UI-only controls, not settings
  if(e.target===$("pitchLow")||e.target===$("pitchHigh"))fixRange(e.target);
  if(e.target===$("gateDb"))$("autoGate").checked=false;   // dragging the gate = manual
  if(e.target===$("gateDb")||e.target===$("fullDb"))fixDb(e.target);
  if(e.target===$("mode"))desc();
  labels();
  document.querySelectorAll("#presets button.on").forEach(b=>b.classList.remove("on"));
  queue();
}

async function load(){
  try{fill(await (await fetch("/api/config")).json());status(t("connected"));}
  catch(e){status(t("connectionFailed"));}
}

// Presets: one button each. Applying one refreshes every control.
async function loadPresets(){
  try{
    const d=await (await fetch("/api/presets")).json();
    $("presets").innerHTML=d.presets.map((n,i)=>`<button data-i="${i}">${PRESET_NAMES[language][i]||n}</button>`).join("");
  }catch(e){}
}
$("presets").onclick=async e=>{
  const b=e.target.closest("button");
  if(!b)return;
  clearTimeout(timer);
  try{
    const r=await fetch("/api/preset?i="+b.dataset.i,{method:"POST"});
    if(!r.ok)throw new Error(r.status);
    fill(await r.json());
    document.querySelectorAll("#presets button").forEach(x=>x.classList.toggle("on",x===b));
    status(t("preset")+": "+b.textContent);
  }catch(err){status(t("offline"));}
};

// Mirror the real LEDs and the audio level while the page is visible.
let lastAttacks=null;
async function poll(){
  if(!document.hidden){
    try{
      const d=await (await fetch("/api/leds")).json(), s=$("strip");
      if(s.children.length!==d.leds.length)s.innerHTML="<b></b>".repeat(d.leds.length);
      d.leds.forEach((h,i)=>{const b=s.children[i];b.style.background=h;b.style.boxShadow=`0 0 8px ${h}`;});
      $("meter").style.width=(d.level*100).toFixed(0)+"%";
      if(liveGate===null||Math.round(liveGate)!==Math.round(d.gate)){liveGate=d.gate;labels();}
      $("audioStat").textContent=`${d.db.toFixed(1)} dB · ${t("onset")} ${d.rise.toFixed(1)} dB · ${d.attacks} ${t("attacks")}`;
      $("pitchNow").textContent=d.note>=0
        ?`${name(d.note)} ${d.cents>=0?"+":""}${Math.round(d.cents)}¢ · ${Math.round(d.conf*100)}%`:"–";
      if(lastAttacks!==null&&d.attacks!==lastAttacks){
        const a=$("attackDot");a.classList.add("on");setTimeout(()=>a.classList.remove("on"),150);
      }
      lastAttacks=d.attacks;
      showTuner(d);
    }catch(e){}
  }
  setTimeout(poll,150);
}

// Guitar input scope: polls only while the card is open and the page is visible.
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
    if(d.lo>lo){const t=Math.min(H,y(d.lo));g.fillRect(0,t,W,H-t);}
    g.strokeStyle="#5b8cff";g.lineWidth=1.5;g.beginPath();
    s.forEach((v,i)=>{const x=i/(s.length-1)*W;i?g.lineTo(x,y(v)):g.moveTo(x,y(v));});
    g.stroke();
  }
  $("adcStat").textContent=`${t("dc")} ${d.dc.toFixed(3)} V · ${t("pp")} ${d.p2p.toFixed(3)} V · ${t("rms")} ${d.rms.toFixed(3)} V · `+
    `${(d.rate/1000).toFixed(2)} kHz · ${d.zc.toFixed(0)} ${t("crossings")} · ${t("adcRail")} ${d.clip} · ${t("outOfRange")} ${d.out} · ${t("adcRestarts")} ${d.restarts} · ${(s.length/Math.max(d.rate,1)*1000).toFixed(0)} ms`;
  let st="OK",cls="ok";
  if(!d.running){st=t("adcNotRunning");cls="bad";}
  else if(d.dc<1.4||d.dc>1.9){st=t("biasOff");cls="info";}
  else if(d.clip>0){st=`${t("clipping")} (${d.clip})`;cls="bad";}
  else if(d.out>0){st=t("outOfRange");cls="info";}
  else if(d.p2p<0.02){st=t("noSignal");cls="info";}
  const c=$("adcState");c.textContent=st;c.className="chip "+cls;
}
async function pollAdc(){
  if(!document.hidden&&$("inputCard").open){
    try{drawAdc(await (await fetch("/api/adc")).json());}catch(e){}
  }
  setTimeout(pollAdc,200);
}

// System card: last restart reason, uptime, memory. Polls only while open,
// and opens itself after an abnormal restart (crash, watchdog, brownout).
let sys=null;
function drawSys(){
  if(!sys)return;
  $("wifiDefault").hidden=!sys.defaultPass;
  const c=$("sysReset");c.textContent=t("rst_"+sys.reset);c.className="chip "+(sys.abnormal?"bad":"ok");
  const p=n=>String(n).padStart(2,"0");
  $("sysUp").textContent=`${Math.floor(sys.up/3600)}:${p(Math.floor(sys.up/60)%60)}:${p(sys.up%60)}`;
  $("sysHeap").textContent=`${Math.round(sys.heap/1024)} KB (${t("lowest")} ${Math.round(sys.minHeap/1024)} KB)`;
}
async function pollSys(first){
  if(first||(!document.hidden&&$("sysCard").open)){
    try{sys=await (await fetch("/api/system")).json();if(first&&sys.abnormal)$("sysCard").open=true;drawSys();}catch(e){}
  }
  setTimeout(pollSys,2000);
}

$("language").addEventListener("change",e=>{language=e.target.value;localStorage.setItem("guitarRgbLanguage",language);applyLanguage();});
applyLanguage();
document.addEventListener("input",onEdit);
document.addEventListener("change",onEdit);
async function calibrateNoise(){
  const button=$("calibrate"),out=$("calibrationStatus");
  button.disabled=true;out.textContent=t("calibrating");
  try{
    const start=await fetch("/api/calibrate",{method:"POST"});
    if(!start.ok){
      const err=await start.json();
      out.textContent=t("calibrationFailed");
      button.disabled=false;return;
    }
    await pollCalibration();
  }catch(e){out.textContent=t("calibrationFailed");button.disabled=false;}
}
async function pollCalibration(){
  const button=$("calibrate"),out=$("calibrationStatus");
  try{
    const c=await (await fetch("/api/calibrate")).json();
    if(c.active){out.textContent=`${t("calibrating")} (${c.windows}/${c.total})`;setTimeout(pollCalibration,250);return;}
    if(c.done){out.textContent=`${t("calibrationDone")} · ${t("noiseGate")}: ${c.gateDb} dB`;fill(await (await fetch("/api/config")).json());}
    else out.textContent=t("calibrationFailed");
  }catch(e){out.textContent=t("calibrationFailed");}
  button.disabled=false;
}
$("calibrate").onclick=calibrateNoise;
$("hit").onclick=async()=>{try{await fetch("/api/hit",{method:"POST"});}catch(e){}};
$("wifiSet").onclick=async()=>{
  const p=$("wifiNew").value,out=$("wifiStatus");
  if(!/^[\x20-\x7e]{8,63}$/.test(p)){out.textContent=t("wifiInvalid");return;}
  if(!confirm(t("wifiConfirm")+"\n\n"+p))return;
  try{
    const r=await fetch("/api/wifi",{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify({password:p})});
    out.textContent=t(r.ok?"wifiSaved":"wifiFailed");
    if(r.ok)$("wifiNew").value="";
  }catch(e){out.textContent=t("wifiFailed");}
};
$("tunerOn").onchange=e=>{hold("tunerOn");fetch("/api/tuner?on="+(e.target.checked?1:0),{method:"POST"}).catch(()=>status(t("offline")));};
$("save").onclick=send;
$("reset").onclick=async()=>{
  if(!confirm(t("noiseGateConfirm")))return;
  try{fill(await (await fetch("/api/reset",{method:"POST"})).json());status(t("defaultsRestored"));}
  catch(e){status(t("offline"));}
};
load();
loadPresets();
poll();
pollAdc();
pollSys(true);
$("ledCount").addEventListener("change",e=>$("ledN").textContent=e.target.value);
</script>
</body></html>
)rawhtml";

static void handleRoot() { server.send_P(200, "text/html", INDEX_HTML); }

static void handleGetConfig() {
  server.send(200, "application/json", ConfigStore::toJson());
}

static void handlePostConfig() {
  String err;
  if (ConfigStore::fromJson(server.arg("plain"), err)) {
    ConfigStore::requestSave();
    server.send(200, "application/json", "{\"ok\":true}");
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
  server.send(200, "application/json", ConfigStore::toJson());
}

static void handlePresets() {
  String out = "{\"presets\":[";
  for (size_t i = 0; i < Presets::count(); i++) {
    if (i) out += ',';
    out += '"';
    out += Presets::name(i);
    out += '"';
  }
  out += "]}";
  server.send(200, "application/json", out);
}

static void handlePreset() {
  const String i = server.arg("i");
  if (i.length() && Presets::apply((size_t)i.toInt())) {
    server.send(200, "application/json", ConfigStore::toJson());
  } else {
    server.send(400, "application/json", "{\"ok\":false,\"error\":\"no such preset\"}");
  }
}

static void handleLeds() {
  String out;
  const uint16_t n = min<uint16_t>(ledCount, ConfigStore::snapshot().ledCount);   // LEDs in use
  out.reserve(n * 10 + 160);
  out += "{\"leds\":[";
  char b[160];
  for (uint16_t i = 0; i < n; i++) {
    snprintf(b, sizeof(b), "%s\"#%02x%02x%02x\"", i ? "," : "", ledBuf[i].r, ledBuf[i].g, ledBuf[i].b);
    out += b;
  }
  const AudioDsp::Snapshot d = AudioDsp::snapshot();
  snprintf(b, sizeof(b),
           "],\"level\":%.3f,\"db\":%.1f,\"gate\":%.1f,\"rise\":%.1f,\"attacks\":%u,\"note\":%d,\"cents\":%.1f,\"conf\":%.2f,\"tuner\":%s}",
           d.level, d.db, d.gateDb, d.rise, (unsigned)d.attacks, d.pitchValid ? d.note : -1, d.cents, d.confidence, TunerMode::active() ? "true" : "false");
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
  char b[200];
  snprintf(b, sizeof(b), "{\"reset\":\"%s\",\"abnormal\":%s,\"up\":%lu,\"heap\":%u,\"minHeap\":%u,\"defaultPass\":%s}",
           ResetReason::key(), ResetReason::abnormal() ? "true" : "false",
           (unsigned long)(millis() / 1000UL), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(),
           WifiAp::usingDefault() ? "true" : "false");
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

void webPortalBegin(const CRGB* leds, uint16_t numLeds) {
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
  server.onNotFound(handleRoot);   // any other path shows the UI
  server.begin();
}

void webPortalLoop() {
  server.handleClient();
  serviceNoiseCalibration();
}
