# Guitar Reactive RGB LED System

## Project Overview

This project turns a DIY electric guitar into a real-time, audio-reactive RGB instrument.

The guitar has **16 WS2812B addressable RGB LEDs** installed on/in the body. A **Seeed XIAO ESP32S3** (or an ESP32-WROOM-32 DevKit) reads the guitar's analog audio signal, analyzes it in real time, and generates visual effects.

The system should eventually react to:

- Guitar volume / amplitude (VU meter)
- Peaks and transients
- Rhythm / beat-like attacks
- Pitch / single-note detection
- Rising and falling pitch
- Low / mid / high frequency energy
- Sustain and decay
- Configurable LED animations and color mappings

The system is **not intended to recognize chords**. Single-note pitch detection is sufficient.

The primary audio source is the **guitar's own electrical output**, not an ambient microphone. This prevents room noise, drums, vocals, and other instruments from affecting the LED behavior.

---

# Hardware

## Main Components

### Controller

**Selected board: Seeed XIAO ESP32S3** (21 × 17.8 mm).

- ESP32-S3: dual-core 240 MHz with hardware floating point, 512 KB SRAM, 8 MB flash, 8 MB PSRAM, Wi-Fi and Bluetooth LE 5 (no Classic Bluetooth).
- Native USB-C: the USB port is the serial port (`/dev/cu.usbmodem…` on macOS), so the baud rate setting does not matter.
- Attach the U.FL Wi-Fi antenna that comes with the board; without it the Wi-Fi range is very short. If the board sits in a shielded control cavity, route the antenna outside the shielding.
- The onboard user LED (orange, GPIO21) shows the system state: it blinks (0.5 s on, 0.5 s off) while booting, stays on when ready, and is off with a short flash every 10 s while a phone or laptop is connected to the `GuitarRGB` access point (the first flash comes right when it joins). If the guitar input fails to start, the LED keeps blinking. The red LED belongs to the battery charger; the firmware does not control it.
- The ESP32-WROOM-32 DevKit (CP2102 USB-UART, serial at **115200** baud) is still supported as the `esp32dev` build.

Build and upload to the XIAO (the default environment), then open the serial monitor:

```bash
pio run -e xiao_esp32s3 -t upload
```

```bash
pio device monitor -e xiao_esp32s3
```

For the DevKit use `-e esp32dev`. `upload_port` in `platformio.ini` names the port on this Mac; change it if the board shows up under another name.

### Board Selection / Compatibility

| Board | Role | Suitable as main controller? |
|-------|------|------------------------------|
| **Seeed XIAO ESP32S3** | Main audio DSP + LED controller | ✅ Yes — **selected** (`xiao_esp32s3`) |
| ESP32-WROOM-32 (ESP32 DevKit) | Main audio DSP + LED controller | ✅ Yes — still supported (`esp32dev`) |
| ESP32-C3 / ESP32-C6 boards | — | ❌ No |
| NodeMCU ESP8266 (serial @ 9600 baud) | Optional / not required | ❌ No |

The firmware supports **ESP32 and ESP32-S3** chips. The real-time audio pipeline (16 kHz sampling, RMS/envelope follower, YIN pitch detection) running *simultaneously* with driving 16 WS2812B LEDs and the Wi-Fi portal needs a dual-core 240 MHz CPU with hardware floating point, and a 12-bit ADC1 channel sampled by DMA.

**ESP32-C3 / C6 boards are not suitable**, however small: they are single-core and have no floating-point unit, and the pitch detector works in `float`. ESP32-S2 boards have no Bluetooth.

The **NodeMCU ESP8266 is not suitable as the main controller** for this project, for the following hardware reasons:

- **ADC:** It exposes only **one ADC input (A0)** at 10-bit resolution. Its sampling rate is limited and is disturbed while Wi-Fi is active, so it cannot provide reliable continuous audio sampling for DSP.
- **CPU / RAM:** It is **single-core (80/160 MHz)** with far less usable RAM, which is marginal for real-time pitch detection and FFT.
- **LED timing:** Bit-banging the WS2812B data line requires interrupts to be disabled during each frame, which conflicts with the ESP8266's Wi-Fi/timing behaviour and risks LED flicker or Wi-Fi instability.

Because both ESP32 boards already provide built-in Wi-Fi and Bluetooth, the ESP8266 is **not needed** for the core system or for the future wireless features. If desired, the ESP8266 could optionally be repurposed later as a **separate UART companion** (e.g. a telemetry or config bridge) talking to the ESP32 over serial at its **9600 baud** rate, but this is explicitly **outside the Phase 0–10 core system** and should not be added unless it solves a demonstrated problem.

### LEDs

- 16 × WS2812B addressable RGB LEDs
- 5V LED power
- Common GND between ESP32, audio circuit, and LED power supply

### Guitar

- DIY electric guitar
- Harley Benton guitar kit passive pickups
- Standard passive guitar electronics:
  - Pickups
  - Volume potentiometer
  - Tone potentiometer
  - Pickup selector
  - Output jack

The preferred audio tap point is the guitar output signal after the volume/control circuitry, so the ESP32 analyzes the actual guitar output.

---

# Audio Input Architecture

The guitar signal must NOT be connected directly to an ESP32 ADC pin without signal conditioning.

The guitar signal is an AC audio waveform and can swing below 0V. ESP32 ADC inputs cannot accept negative voltage.

The input stage should therefore:

1. Present a high impedance load to the passive guitar pickup/output.
2. AC-couple the signal.
3. Bias the signal around approximately 1.65V.
4. Keep the signal within the ESP32 ADC input range.
5. Optionally provide adjustable gain/filtering.

Initial architecture:

```text
Guitar Output
     |
     +---------------------> Amplifier
     |
     +--> High-Z Buffer
              |
           AC coupling
              |
        1.65V bias point
              |
          ESP32 ADC
```

## Buffer / Op-Amp

Selected: **MCP6022-I/P** (DIP-8, dual), powered from the ESP32's 3.3V pin.

Why:

- Runs from 2.5-5.5V and is rail-to-rail on input and output, so it works on a single 3.3V supply.
- Powered from 3.3V, its output cannot exceed the ESP32 ADC's input limit. The supply itself protects the ADC.
- CMOS inputs draw about 1pA, so a 2.2MΩ bias resistor works, keeping the load on the passive pickups light.
- Low noise (8.7 nV/√Hz) and 10MHz gain-bandwidth, far more than guitar audio needs. Unity-gain stable.
- Faster op-amps can ring when driving a capacitor directly. The 1kΩ resistor between the output and the 22nF anti-alias capacitor isolates that load; keep it.

Not used:

- TL072 / TL082 / NE5532 / OPA2134: need about 7V or more and are not rail-to-rail, so they cannot run from 3.3V. On a 9V supply their output could exceed the ESP32's 3.3V input limit and would need extra clamping.
- LM358: on 3.3V its output only reaches about 1.8V, leaving almost no headroom above the 1.65V bias.
- MCP6002: works in the same circuit (same pinout, 1.8-6V), but about 3x noisier with 1MHz bandwidth.

Do not assume an op-amp is automatically suitable just because it is available. Check supply voltage, input/output range, biasing requirements, and the actual circuit before implementation.

## ADC

Start with the **ESP32 internal ADC**.

Do NOT add ADS1115 or MCP3201 just because they have higher nominal resolution. They are not the preferred solution for this audio application.

The project does not require studio-quality audio recording.

A dedicated audio ADC such as PCM1808 could be considered later if the ESP32 ADC proves to be the limiting factor, but it is explicitly **not a requirement for Phase 1**.

---

# LED Signal Path

The ESP32 drives the WS2812B data line.

Recommended:

```text
XIAO D10 (DevKit: GPIO18)
   |
  330Ω
   |
WS2812B DIN
```

Place the 330Ω resistor close to the first LED.

Add a bulk capacitor across the LED supply:

```text
5V ----+---- WS2812B
       |
     1000µF
       |
GND ---+
```

For a more robust design, consider a 74AHCT125 / 74HCT14 level shifter for converting the ESP32's 3.3V logic to a 5V WS2812 data signal.

For only 16 LEDs, direct 3.3V data may work depending on LED type, wiring, and power conditions, but a level shifter is preferred for a production-quality installation.

---

# Important Electrical Rules

- Never feed a negative guitar waveform directly into an ESP32 ADC.
- Never feed more than the permitted ADC voltage into the ESP32.
- ESP32, audio circuit, and LED power supply must share a suitable common ground.
- Do not power 16 WS2812 LEDs from an ESP32 GPIO.
- LEDs need their own suitable 5V power source.
- Keep high-current LED wiring separate from the sensitive analog audio path where possible.
- Keep the analog audio wiring short and away from LED power/data wiring.
- Use a star/common grounding strategy where practical to reduce LED switching noise.
- Add local decoupling capacitors around the ESP32 and analog circuit.

---

# Project Goals

## Functional Goals

The final system should be able to:

### 1. VU Meter

LED brightness or LED position should follow guitar signal amplitude.

Example:

```text
Low volume     -> few/dim LEDs
Medium volume  -> more LEDs
High volume    -> many/bright LEDs
Peak           -> temporary flash/accent
```

### 2. Transient / Attack Detection

Detect strong changes in amplitude, such as:

- Pick attack
- Strong strum
- Palm-muted hit
- Accented note

These events can trigger short LED flashes or color changes.

### 3. Rhythm Response

Detect repeated attacks/transients and create rhythm-reactive effects.

This does not need to be a sophisticated music beat tracker. The system primarily needs to react musically to guitar attacks.

### 4. Pitch Detection

Detect the fundamental frequency of a **single guitar note**.

Chord recognition is explicitly out of scope.

Example:

```text
E2 ≈ 82.4 Hz
A2 ≈ 110.0 Hz
D3 ≈ 146.8 Hz
G3 ≈ 196.0 Hz
B3 ≈ 246.9 Hz
E4 ≈ 329.6 Hz
```

The implementation should convert detected frequency to a musical note and optionally MIDI note number.

### 5. Rising / Falling Pitch

Track pitch over time.

Example:

```text
E -> F# -> G -> A
```

can produce a rising LED animation.

Similarly:

```text
A -> G -> F# -> E
```

can produce a falling animation.

### 6. Frequency Energy

The system may analyze low/mid/high frequency energy to create effects.

This can be implemented with FFT or digital filters depending on CPU/memory requirements.

FFT is useful for spectrum analysis, but it is not mandatory for pitch detection.

---

# DSP Architecture

The audio processing pipeline should be modular.

Recommended architecture:

```text
ADC
 |
 v
Audio Buffer
 |
 +--> DC removal / normalization
 |
 +--> Amplitude / RMS
 |
 +--> Peak / transient detector
 |
 +--> Pitch detector
 |
 +--> Frequency-band analysis
 |
 v
Feature State
 |
 v
Effect Engine
 |
 v
WS2812 LEDs
```

## Sampling

Choose a suitable sample rate for guitar audio.

Start around:

- 8 kHz or
- 16 kHz

and benchmark CPU/memory usage.

For pitch detection of low guitar notes, use sufficiently large analysis windows.

The lowest standard guitar fundamental is around 82 Hz, so the algorithm must have enough observation time to distinguish low-frequency notes.

Do not optimize for minimum latency at the expense of unstable pitch detection.

---

# Pitch Detection

Pitch detection should be implemented separately from FFT.

Preferred algorithms to investigate:

1. Autocorrelation
2. YIN
3. McLeod Pitch Method (MPM)

Start with autocorrelation or YIN because the target is monophonic guitar notes.

Pitch detection should provide:

```cpp
struct PitchState {
    bool valid;
    float frequencyHz;
    float confidence;
    int midiNote;
    float cents;
};
```

Use confidence thresholds and smoothing to prevent LED flickering between incorrect notes.

Pitch detection should include:

- Noise gate
- Minimum amplitude threshold
- Confidence threshold
- Temporal smoothing
- Hysteresis
- Optional note hold time
- Optional attack/release behavior

---

# Audio Feature Model

Create a central state structure instead of letting each LED effect read raw ADC data independently.

Example:

```cpp
struct AudioFeatures {
    float rms;
    float peak;
    float normalizedLevel;

    bool attackDetected;
    float attackStrength;

    bool pitchValid;
    float frequencyHz;
    float pitchConfidence;
    int midiNote;
    float cents;

    float lowEnergy;
    float midEnergy;
    float highEnergy;

    float pitchVelocity;
};
```

Effects consume this state.

This keeps DSP separate from visualization.

---

# LED Effect Engine

The LED code should be independent from audio acquisition.

Recommended interface:

```cpp
class Effect {
public:
    virtual void update(const AudioFeatures& audio, uint32_t now) = 0;
};
```

Possible effects:

## Effect 1 - VU Meter

Map normalized amplitude to LED count.

## Effect 2 - Peak Flash

Normal VU meter with a short white/color flash when an attack is detected.

## Effect 3 - Pitch Color

Map musical notes or pitch classes to colors.

Example:

```text
C  -> red
C# -> orange
D  -> yellow
D# -> green
E  -> cyan
F  -> blue
F# -> violet
G  -> magenta
...
```

The exact palette should be configurable.

## Effect 4 - Pitch Position

Map pitch/frequency to LED position.

Low notes can illuminate one side and high notes the other.

## Effect 5 - Rising/Falling

Use pitch velocity:

```text
pitchVelocity > threshold
    -> rising animation

pitchVelocity < -threshold
    -> falling animation
```

## Effect 6 - Frequency Bands

Divide the 16 LEDs into low/mid/high regions.

Example:

```text
LED 0-4    -> low
LED 5-10   -> mid
LED 11-15  -> high
```

## Effect 7 - Sustain

When a note continues:

- attack = bright
- sustain = stable/dimmed
- release = gradual fade

---

# Software Architecture

Use a modular architecture.

Suggested project structure:

```text
src/
  main.cpp

  audio/
    AudioInput.cpp
    AudioInput.h
    AudioBuffer.cpp
    AudioBuffer.h

  dsp/
    AudioFeatures.cpp
    AudioFeatures.h
    PitchDetector.cpp
    PitchDetector.h
    EnvelopeDetector.cpp
    EnvelopeDetector.h
    FrequencyAnalyzer.cpp
    FrequencyAnalyzer.h

  leds/
    LedController.cpp
    LedController.h

  effects/
    Effect.h
    VuEffect.cpp
    VuEffect.h
    PitchEffect.cpp
    PitchEffect.h
    RhythmEffect.cpp
    RhythmEffect.h
    SpectrumEffect.cpp
    SpectrumEffect.h

  config/
    Config.h
```

Use PlatformIO if possible.

---

# Development Phases

## Phase 0 - Hardware Validation

Goal: Verify the hardware independently.

Tasks:

- Verify ESP32 programming.
- Verify 16 WS2812 LEDs.
- Verify LED power supply.
- Verify common ground.
- Verify LED data signal.
- Run a simple rainbow/chase test.

Acceptance criteria:

- All 16 LEDs work.
- No random flickering.
- ESP32 remains stable.

Do not start DSP work until this phase works.

---

## Phase 1 - Analog Guitar Input

Goal: Read the guitar waveform safely.

Tasks:

- Build high-impedance input buffer.
- Add AC coupling.
- Create 1.65V bias.
- Connect to an ESP32 ADC pin.
- Read raw ADC values.
- Remove DC offset in software.
- Plot/log ADC samples.

Acceptance criteria:

- Guitar signal is visible in Serial Plotter or equivalent.
- No clipping under normal guitar playing.
- No negative ADC readings.
- ADC input stays within safe limits.
- Amplifier output remains usable when ESP32 input is connected.
- Guitar tone is not audibly degraded.

Do not implement pitch detection yet.

---

## Phase 2 - VU Meter

Goal: Make LEDs respond to guitar amplitude.

Tasks:

- Calculate DC-corrected amplitude.
- Implement envelope follower / RMS.
- Normalize the signal.
- Implement attack and release smoothing.
- Map level to 16 LEDs.

Acceptance criteria:

- Soft playing produces low LED levels.
- Hard playing produces high LED levels.
- LED response is smooth.
- No visible flicker.
- No significant latency.

---

## Phase 3 - Peak / Attack Detection

Goal: Detect individual guitar attacks.

Tasks:

- Calculate short-term envelope.
- Compare against previous envelope.
- Add threshold and hysteresis.
- Add cooldown/refractory period.
- Produce attack strength from 0.0 to 1.0.

Acceptance criteria:

- Individual picked notes generate attacks.
- Sustained notes do not repeatedly trigger attacks.
- Strong strums produce stronger attacks.

---

## Phase 4 - Pitch Detection

Goal: Detect single-note guitar pitch.

Tasks:

- Implement autocorrelation or YIN.
- Start with the standard guitar range.
- Detect E2 through at least E5 if practical.
- Calculate confidence.
- Convert frequency to MIDI note.
- Calculate cents deviation.
- Smooth pitch over time.

Acceptance criteria:

- Open strings are reliably detected.
- Single fretted notes are reliably detected.
- Noise does not continuously create false notes.
- Pitch changes do not cause excessive LED flicker.

Do not attempt chord recognition.

---

## Phase 5 - Pitch Movement

Goal: Detect rising/falling notes.

Tasks:

- Maintain previous stable pitch.
- Calculate pitch delta per unit time.
- Smooth pitch velocity.
- Detect rising/falling trends.
- Trigger directional animations.

Acceptance criteria:

- Slides upward produce a visually rising effect.
- Slides downward produce a visually falling effect.
- Vibrato does not constantly trigger large directional movements.

---

## Phase 6 - Frequency Analysis

Goal: Add richer audio-reactive effects.

Possible implementations:

- FFT
- Goertzel filters
- IIR/FIR band-pass filters

Analyze:

- Low
- Mid
- High

frequency energy.

Acceptance criteria:

- Low-frequency guitar content produces low-band activity.
- Pick/high-frequency content produces high-band activity.
- Effects remain stable while LEDs update.

FFT is optional for the first working version.

Current firmware (`lib/dsp/BandAnalyzer`): IIR crossovers (24 dB per octave) at 250 Hz and 1 kHz instead of an FFT, because they are cheap and add no block delay. Each band learns its own noise while the gate is closed and gives a level from 0 to 1 covering the loudest 30 dB below full scale. Mid and high are raised by 4 and 10 dB, since a guitar has less energy there.

## Tempo

`lib/dsp/TempoTracker` finds the tempo (60-180 BPM) from the times of the picks. It needs about six steady picks, 2-5 s of playing, accepts uneven timing and left-out notes, and treats steady eighth notes as the beat they divide. It reports no tempo for free playing, and forgets the tempo a few seconds after you stop.

---

## Phase 7 - Effect Engine

Goal: Build the final visual system.

Implement:

- VU Meter
- Peak Flash
- Pitch Color
- Pitch Position
- Rising/Falling
- Frequency Bands
- Sustain
- Rainbow
- Breathing
- Static/Manual color

All effects should use the common `AudioFeatures` structure.

Avoid blocking delays.

Use `millis()` or another non-blocking timing approach.

---

## Phase 8 - Mode Control

Add a physical button or rotary encoder.

Possible modes:

```text
0 - VU
1 - Peak
2 - Pitch
3 - Pitch Direction
4 - Frequency Bands
5 - Hybrid
6 - Rainbow
7 - Custom
```

A long press may control brightness.

A short press changes effect.

Current firmware (`src/ModeButton.cpp`): one push button from XIAO D1 (DevKit GPIO25) to GND, using the internal pull-up, no other parts. A **short press** applies the next favorite preset (see Presets), or the next of all presets while there are no favorites. It wraps around after the last, starts with the first one after boot, and turns the LEDs on if they are off. **Holding it for 0.8 s** turns the LEDs on or off. **Holding it for 3 s** switches Wi-Fi on or off instead, and the LEDs return to how they were before the press. Presses are debounced (30 ms) and go through the same settings merge and deferred save as the web page. Over USB serial, `button down` / `button up` simulate a press with no button wired.

---

## Phase 9 - Power / Guitar Integration

Integrate the electronics into the guitar.

Tasks:

- Secure ESP32.
- Secure analog audio circuit.
- Secure LED wiring.
- Add appropriate power regulation.
- Add decoupling.
- Add connectors for serviceability.
- Separate analog and high-current LED wiring.
- Test with strings, pickups, pots, and output jack fully installed.

If using a battery:

```text
Battery
  |
Protection / Charger
  |
5V Regulation
  |
+---- ESP32
+---- WS2812
```

The exact power architecture must be selected based on the battery voltage, LED current, and desired operating time.

---

## Phase 10 - Optimization

Optimize only after the complete system works.

Measure:

- ADC sampling stability
- DSP CPU usage
- LED update time
- RAM usage
- Latency
- Pitch detection accuracy
- Noise floor
- Battery consumption

Do not prematurely add a high-end external ADC.

---

# Important Design Constraints

## No microphone in the primary design

The primary system should analyze the guitar's electrical output.

An INMP441 microphone may be added later as an optional ambient/audio mode, but it is not required for the main guitar-reactive system.

## No chord recognition

Do not spend development time on chord recognition.

Single-note pitch detection is sufficient.

## Do not block the main loop

Avoid:

```cpp
delay(...)
```

for effect timing.

Use non-blocking timing.

## LED updates must not destroy audio timing

Audio sampling must remain deterministic enough for DSP.

Prefer buffered sampling and separate processing from LED rendering.

## Keep DSP and LED rendering separate

The audio layer should produce features.

The effect layer should consume features.

---

# Initial Pin Plan

| Function | XIAO ESP32S3 | ESP32 DevKit |
|---|---|---|
| Guitar input (buffer output, through the 1kΩ) | **D0** (GPIO1, ADC1_CH0) | GPIO34 (ADC1_CH6) |
| WS2812B data (through the 330Ω) | **D10** (GPIO9) | GPIO18 |
| Mode button (to GND; short press next preset, 0.8 s LEDs on/off, 3 s Wi-Fi on/off) | D1 (GPIO2) | GPIO25 |
| Buffer supply | 3V3 | 3V3 |
| Common ground | GND | GND |

XIAO pin positions, USB-C at the top and the components facing you: the left edge is D0–D6 from the top; the right edge is 5V, GND, 3V3, D10, D9, D8, D7 from the top. The guitar input (D0) and the LED data (D10) are on opposite edges, and the buffer's 3V3/GND and the LED GND are on the same edge as D10.

The drawings in `hardware/` label the buffer output for the XIAO (`D0`, or `OUT` on the PCBs); on the DevKit it goes to GPIO34.

Pin choices on the XIAO:

- The guitar input must be an **ADC1** pin: ADC2 cannot be used while Wi-Fi is on. D0–D5 and D8–D10 are ADC1 pins.
- D6 (GPIO43) is avoided for the LEDs: the boot ROM prints its log on it, which would show as random colours at every reset. D2 (GPIO3) is a strapping pin.
- D4/D5 (I2C) stay free for a future IMU.
- On the XIAO ESP32S3 **Sense**, the microSD slot shares D8–D10.

On the DevKit, GPIO34 is input-only and is suitable for ADC input.

Do not blindly assume every ESP32 development board has identical pin labeling. Verify the exact board before wiring.

Avoid using ESP32 boot-strapping pins unnecessarily.

---

# Wi-Fi Control Portal (current firmware)

The ESP32 runs its own Wi-Fi access point and serves a control page. No router or app is needed.

```text
Wi-Fi network : GuitarRGB
Password      : guitarled   (default; change it on the page)
URL           : http://192.168.4.1/   (or http://guitar.local/ on macOS/iOS)
```

**Change the default password**: it is published here, so anyone nearby could control the LEDs. Open **Settings > Wi-Fi password**, type a new one (8-63 characters, no accented letters) and press **Change**. The board saves it and restarts, and every device has to join `GuitarRGB` again with the new password. **Reset settings** does not change it, and `GET /api/config` does not contain it. If you forget it, connect USB and send `wifi reset` over serial: the password is `guitarled` again. The firmware side is `src/WifiAp.cpp`.

The page has three tabs. The live LEDs and the on/off switch stay at the top of all of them:

| Tab | What is there |
|---|---|
| **Lights** | The current look with brightness, **Test pick** and **Customize**, and all looks to choose from: **With guitar** (grouped by what drives them: the note, each pick, the loudness), **Ambient**, and **Mine** (favorites and your own) |
| **Tuner** | Opening it switches the tuner on, leaving it switches it off |
| **Settings** | Guitar sensitivity, LED strip, power saving, Wi-Fi password, software update, diagnostics, language. Each row shows its current value and opens on a tap |

**Customize** opens under the current look and shows only what its effect uses: effect, speed, trail, color, and the note colors (12 pitch classes, C to B, any octave) as five ready-made sets or one by one. A changed look is marked "changed" and **Undo changes** brings it back.

Changes apply at once; there is no Apply button. The page sends only the setting you changed. It also follows changes made elsewhere (the button on the guitar, USB serial, another phone) through a revision number in `/api/leds`, and says so when the guitar cannot be reached. The language is Turkish or English, kept per phone.

**Settings > LED strip** has the LED count, the direction, the current limit, and the notes at the start and end of the strip (pitch → position range). Mappings are per single note, not per chord, because chord recognition is out of scope.

**LED count** (8, 10 or 16) sets how many LEDs are on the strip, with no rebuild. Every effect, the pitch → position range and the tuner spread over that many LEDs; the rest of the 16-LED buffer stays black. Changing it blanks the strip and restarts the effect. **Reset settings** keeps the LED count and the current limit, since they describe the hardware rather than an effect. Over USB serial any count from 1 to 16 can be set, e.g. `{"ledCount":12}`; the page then adds 12 to the list.

**Current limit** (100-1000 mA, default 500) protects the LED power supply. Before each frame FastLED estimates the LED current from the colors and brightness; a frame that would exceed the limit is dimmed to fit, other frames are untouched. So at high brightness mostly-white effects stop getting brighter while single-color ones still do. Things to know:

- It is an estimate, not a measurement: FastLED counts ~43 mA per LED at full white, and some WS2812B draw up to 60 mA. Set the limit about 30% below what the supply can deliver.
- 16 LEDs at full white are ~710 mA in this estimate, so 750 mA and above never limits.
- It covers the LEDs only. If the ESP32 runs from the same supply, leave room for its Wi-Fi peaks (several hundred mA).
- Presets do not change it. Over USB serial: `{"ledMaxMa":400}`.

Effects (the number is what saved settings store; new effects are only ever appended):

| # | Group | Effect | Behaviour |
|---|---|---|---|
| 0 | Ambient | Static color | One color on every LED |
| 1 | Ambient | Rainbow | Scrolling rainbow. Speed |
| 2 | Ambient | Breathing | Static color fading in and out. Speed |
| 9 | Ambient | Twinkle | Random LEDs light in the static color (blended toward white) and fade. Speed = stars per second (~1-21), Trail = glow time |
| 10 | Ambient | Scanner | One smooth dot in the static color bounces end to end with a fading tail. Speed = sweep rate, Trail = tail |
| 11 | Ambient | Ocean | FastLED ocean palette drifting along the strip with a slow shimmer. Speed = drift |
| 12 | Ambient | Lava | FastLED lava palette drifting along the strip with a slow shimmer. Speed = drift |
| 20 | Ambient | Police lights | The two halves of the strip flash red and blue in turn, two quick flashes per side. Speed = flash rate (one red + blue cycle 1.6-0.4 s) |
| 21 | Ambient | Northern lights | Green, teal and violet palette with dark gaps drifting along the strip with a slow shimmer. Speed = drift |
| 29 | Ambient | Color wipe | A new color sweeps over the previous one, stepping through the note colors. Speed |
| 30 | Ambient | Theater chase | Every third LED lit in the static color, stepping along over a dim glow. Speed = 1-15 steps/s |
| 31 | Ambient | Bouncing balls | Three balls in note colors fall under gravity and lose height per bounce, then are thrown up again. Speed, Trail |
| 32 | Ambient | Meteor | A bright head falls from the far end, its tail burns out unevenly; next color each time. Speed, Trail |
| 33 | Ambient | Juggle | 3 dots (4 from 12 LEDs up) in note colors swing end to end at different rates. Speed, Trail |
| 34 | Ambient | Plasma | Colors from three slow waves flowing through each other. Speed |
| 35 | Ambient | Confetti | Specks in random note colors pop up and fade. Speed = ~2-28 per second, Trail = how long they last |
| 36 | Ambient | Candle | Static color flickering like a flame. Speed = restlessness |
| 37 | Ambient | Firework show | Fireworks by themselves, in random note colors. Speed = how often and how fast, Trail = glow |
| 3 | Whole strip | VU meter | Lit LED count follows level (readme Effect 1) |
| 4 | Whole strip | Pitch color | All LEDs take the current note's color (readme Effect 3) |
| 15 | Whole strip | Center VU | Level bar grows from the middle to both ends, soft edge, green centre to red ends |
| 13 | Whole strip | Peak flash | VU meter plus a mostly white flash (slightly tinted by the note) on each attack, strength max(0.35, attack strength), fading in ~120 ms (readme Effect 2) |
| 14 | Whole strip | Sustain | Whole strip in the note color: full on a pick, follows the level while the note rings, then fades. Trail = fade time (~0.1-2 s) (readme Effect 7) |
| 16 | Whole strip | Fire | Fire2012-style flames rising from LED 0. Sparking grows with level, attacks add heat at the base, embers when silent. Trail = flame height |
| 22 | Whole strip | Pulse | Each pick makes the whole strip beat like a heart in the note color: a strong pulse and a softer one 180 ms later. After 2 s with no attack and the level at 0 it keeps a slow, dim heartbeat in the static color. Speed = idle heart rate (40-120 BPM), Trail = how long each beat glows |
| 23 | Whole strip | Peak hold VU | Level bar in the note color (static color with no note), brighter toward its tip, with a white dot that holds the peak for 0.6 s and then falls back. Speed = how fast the peak dot falls |
| 26 | Whole strip | Frequency bands | Low (red), mid (green) and high (blue) each have their part of the strip, 5 + 6 + 5 LEDs of 16; a bar grows from the middle of each part. Trail = fall-back (readme Effect 6) |
| 27 | Whole strip | Tone color | One color on the whole strip, mixed from the bands: red for a dark tone, green in the middle, blue for a bright one. Brightness follows the playing |
| 28 | Whole strip | On the beat | The two halves flash in turn on every beat of the tempo found in your playing, in the note color, also between picks. Without a tempo each pick flashes the whole strip. Trail = glow time |
| 5 | Moving | Pitch position | Dot at the note's place between lowest and highest note, with a trail (readme Effect 4) |
| 6 | Moving | Pitch direction | Bands travel up while pitch rises, down while it falls, still on a steady note (readme Effect 5) |
| 7 | Moving | Note flow | Each note's color enters at one end and scrolls along the strip |
| 8 | Moving | Ripple | Each pick sends pulses outward from the note's position |
| 17 | Moving | Sparkle | Each attack lights 2-10 random LEDs (more for harder picks) in the note color blended toward white; a ringing note adds occasional dimmer sparks. Trail = fade |
| 18 | Moving | Comet | Each attack launches a comet from LED 0 in the note color, up to 4 at once. Speed x pick strength = comet speed, Trail = tail |
| 19 | Moving | Step chase | Each attack moves a 4-LED block one block along the strip with a ~60 ms glide, wrapping around. Brightness follows the level, Trail = fade (readme "rhythm response") |
| 24 | Moving | Center burst | Each attack bursts out from the middle toward both ends (further for harder picks), whiter at the core and in the note color at the edge, leaving an afterglow. Speed = growth rate, Trail = afterglow |
| 25 | Moving | Note rain | Each attack drops a raindrop in the note color from the far end; it falls toward LED 0 under gravity and splashes there. A ringing note adds smaller drops (up to ~3/s). Speed = gravity, Trail = tail |
| 38 | Moving | Fireworks | Each pick sends up a rocket (~0.3 s) that bursts with a white flash into crackling sparks in the note color, up to 3 at once; harder picks fly higher and burst wider. Speed = climb, Trail = glow |
| 39 | Whole strip | Lightning | Each pick strikes 3-4 nearly white flashes, each on its own part of the strip, wider for harder picks, over a faint glow in the note color |
| 40 | Moving | Paint | Each pick sweeps its note color over the previous one; it stays until the next pick and dries out. Speed = sweep, Trail = how long it lasts |
| 41 | Moving | Sound wave | The loudness starts in the middle and travels to both ends in the note color. Speed |
| 42 | Whole strip | Loud rainbow | A rainbow that gets brighter and faster with the level, white glitter on each pick. Speed |

Notes:

- Effects that color by note use the **static color** while no pitch is known. Peak flash uses white. Sustain keeps the last note color through its fade. Police lights always use red and blue; Frequency bands and Tone color always use red, green and blue.
- To try audio effects without a guitar, press **Test pick** on the Lights tab (a random note in the pitch → position range), or send `hit` (or `hit N` for MIDI note N) over USB serial: it acts like a hard pick on that note, ringing for 1 s.
- Everything with a direction respects **Reverse**.
- The page shows Speed, Trail, Color and Note colors only when the selected effect uses them (`USES` in `src/WebPortal.cpp`).
- Pitch direction caps band speed so a note jump does not alias into backwards motion, and ignores pitch changes under 1.5 semitones/s so vibrato does not read as movement.
- Fire's cooling and sparking ranges were tuned for 16 LEDs by simulating the heat model: Fire2012's defaults (made for ~30 LEDs) flood a short strip with heat at high level.

## Tuner

Open the **Tuner** tab and play one string. It shows the note, the cents and a needle. On the strip the two center LEDs turn green when the note is within 3 cents; otherwise a dot shows how far off it is (amber when close, red when further), and both end LEDs show the note's color. The tuner replaces the current effect while the tab is open, also with the LEDs switched off. If a phone goes away with the tab open, the tuner stays on: the Lights and Settings tabs then show a **Turn off** button, and a restart switches it off too.

## Presets

A preset is a one-tap look; the page simply calls them looks. It sets only the **effect, speed, trail, static color and note colors**. It never changes power, brightness, the current limit, pitch range, Reverse or the audio analysis settings (noise gate, full scale, release, attack threshold and pitch confidence).

| # | Preset | Effect | Speed | Trail | Colors |
|---|---|---|---|---|---|
| 0 | Classic VU | VU meter | 50 | 50 | Rainbow |
| 1 | Rainbow notes | Pitch color | 50 | 50 | Rainbow |
| 2 | Melody trail | Pitch position | 50 | 85 | Rainbow |
| 3 | Slide | Pitch direction | 60 | 40 | Neon |
| 4 | Blues | Note flow | 30 | 80 | Ice |
| 5 | Stage | Ripple | 75 | 30 | Neon |
| 6 | Metal | Ripple | 95 | 15 | Fire |
| 7 | Chill | Breathing | 15 | 50 | static #ff8c1a |
| 8 | Party | Rainbow | 80 | 50 | - |
| 9 | Campfire | Fire | 50 | 70 | - |
| 10 | Night ocean | Ocean | 20 | 50 | - |
| 11 | Strobe | Peak flash | 50 | 50 | Neon |
| 12 | Sparks | Sparkle | 50 | 40 | Neon |
| 13 | Rhythm | Step chase | 50 | 50 | Neon |
| 14 | Starry night | Twinkle | 30 | 80 | static #b0c8ff |
| 15 | Police | Police lights | 60 | 50 | - |
| 16 | Northern lights | Northern lights | 25 | 50 | - |
| 17 | Heartbeat | Pulse | 35 | 50 | Fire, static #ff1030 |
| 18 | Peak meter | Peak hold VU | 40 | 50 | Rainbow, static #00ff60 |
| 19 | Explosion | Center burst | 80 | 40 | Neon |
| 20 | Rain | Note rain | 45 | 70 | Ice |
| 21 | Ice comet | Comet | 70 | 65 | Ice |
| 22 | Sunset | Note flow | 25 | 85 | Sunset |
| 23 | Lava lamp | Lava | 12 | 50 | - |
| 24 | Spectrum | Frequency bands | 50 | 45 | - |
| 25 | Tone color | Tone color | 50 | 50 | - |
| 26 | On the beat | On the beat | 50 | 45 | Neon, static #ff40a0 |
| 27 | Color wipe | Color wipe | 40 | - | Rainbow |
| 28 | Theater lights | Theater chase | 45 | - | static #ffb040 |
| 29 | Bouncing balls | Bouncing balls | 50 | 30 | Neon |
| 30 | Meteor | Meteor | 55 | 70 | Fire |
| 31 | Juggle | Juggle | 45 | 55 | Rainbow |
| 32 | Plasma | Plasma | 35 | - | - |
| 33 | Confetti | Confetti | 60 | 70 | Neon |
| 34 | Candle | Candle | 50 | - | static #ff7a18 |
| 35 | Firework show | Firework show | 50 | 55 | Neon |
| 36 | Fireworks | Fireworks | 60 | 55 | Neon |
| 37 | Thunder | Lightning | - | - | Ice, static #5080ff |
| 38 | Paint | Paint | 60 | 80 | Rainbow |
| 39 | Sound wave | Sound wave | 55 | - | Rainbow, static #00c8ff |
| 40 | Loud rainbow | Loud rainbow | 50 | - | - |

Note color sets (C to B):

```text
Rainbow  ff0000 ff7f00 ffff00 7fff00 00ff00 00ff7f 00ffff 007fff 0000ff 7f00ff ff00ff ff007f
Fire     ff0000 ff2200 ff4800 ff6a00 ff8c00 ffb200 ffd400 ffb200 ff8c00 ff6a00 ff4800 ff2200
Ice      00ffff 00d4ff 00aaff 007fff 0055ff 002aff 0000ff 002aff 0055ff 007fff 00aaff 00d4ff
Neon     ff00ff 00ffff aaff00 ff0080 00ff80 ffff00 8000ff 00aaff ff5500 ff00aa 00ff00 0055ff
Sunset   ff0000 ff3300 ff6600 ff9900 ff6633 ff3366 ff0066 cc0099 9900cc cc0099 ff0066 ff3333
```

The preset table lives in firmware (`src/Presets.cpp`, name + partial settings JSON) and is applied through the same settings merge and 2-second deferred save as the web page, so the Phase 8 mode button can cycle presets without a phone. `GET /api/presets` also returns what each one sets, so the page can draw its colors, group it by effect and recognize the one in use after a reload.

**Favorites:** choose a look and tap ☆ next to its name. They are listed under **Mine**. The button on the guitar then goes through the favorites only.

**Your own presets:** choose a look, change it under **Customize**, type a name and press **Save**. There is room for 8; saving under an existing name replaces it. While one is in use, **Customize** has a button to delete it. Own presets have ids 100-107. They and the favorites are kept apart from the settings, so **Reset settings** does not remove them.

## Silence and power saving

Both are off by default, in **Settings > Power saving**:

- **Silence effect** (`idleSec`, `idleMode`): after the chosen time without playing, a calm ambient effect takes over. Your effect returns with the next note. It only stands in for effects that need audio, and the saved settings do not change.
- **Wi-Fi off when unused** (`wifiOffMin`): Wi-Fi goes off after that many minutes without a connected device. Hold the button on the guitar for 3 s to switch it back on, or switch the board off and on: Wi-Fi is always on after a restart.

## Firmware update over Wi-Fi

1. Change the default Wi-Fi password if you have not yet. Updates are refused until then, because anyone nearby could install firmware with the published one.
2. Build: `pio run -e xiao_esp32s3` (or `esp32dev`). The file is `.pio/build/<board>/firmware.bin`.
3. Open **Settings > Software update** on the page, choose the file and press **Install**. The strip fills up in blue while it is written. The board restarts and the page shows the running version.

The new firmware goes into a second app slot, so a broken or interrupted upload changes nothing, and a file for the other board is refused. The first start is a trial of about 10 s with the guitar input running. If the board restarts before that, for example because of a crash, the old firmware comes back. So do not switch it off in the first seconds. Settings are kept.

An ESP32 DevKit flashed with an older version of this project needs one more update over USB first, because its flash had a single app slot. The XIAO already has two. The firmware side is `src/FirmwareUpdate.cpp`.

**Settings > Guitar sensitivity** always uses the physical guitar input (XIAO D0, DevKit GPIO34). It shows a live level meter with a pick indicator and one main control, **Sensitivity**: full scale the other way round, 0 % = 0 dB, 100 % = -40 dB. **Fine tuning** holds the rest (see Audio Analysis below):

- **Filter noise automatically** (on by default): keeps the noise gate a few dB above the measured noise by itself. Switching it off shows the manual **Noise limit** and **Measure**.
- **Measure** listens to eight consecutive 250 ms windows while the strings are muted, sets a manual noise gate 10 dB above the noisiest measured RMS window, and keeps full scale at least 6 dB above the gate.
- **Pick threshold** (attack threshold), **Note certainty** (pitch confidence) and **Fade after playing** (release time).

The note, the low/mid/high levels and the tempo being heard are in **Settings > Diagnostics**.

Settings apply to the LEDs immediately and are saved to flash (NVS) after 2 seconds without further changes, so they survive power cycles.

API (JSON):

```text
GET  /api/config   current settings, plus their revision "rev"
POST /api/config   partial or full update, applied live; returns the new "rev"
POST /api/reset    restore defaults
GET  /api/leds     {"leds": [...], "level", "db", "gate", "rise", "attacks", "note", "cents", "conf", "tuner", "bands", "bpm", "rev"}: LED colors (LED 0 first), audio level, noise gate in use, pitch, whether the tuner is on, low/mid/high levels (0-1), tempo (0 = none) and the settings revision
POST /api/tuner?on=1    tuner on the LEDs on (1) or off (0)
POST /api/wifi     {"password": "..."}: save a new Wi-Fi password and restart the board
POST /api/hit      synthetic hard pick on a random note in the pitch range, returns {"midi"}
GET  /api/adc      guitar input stats + latest 512 samples
GET  /api/system   {"reset", "abnormal", "up", "heap", "minHeap", "defaultPass", "version", "trial"}: last restart reason, uptime (s), free heap now and lowest (bytes), whether the Wi-Fi password is still the default, firmware version (git), whether new firmware is still on trial
POST /api/calibrate   start noise-floor calibration (requires a live ADC)
GET  /api/calibrate   calibration progress/result
GET  /api/presets  {"presets": ["Classic VU", ...], "looks": [{"mode", "speed", ...}, ...], "user": [{"id", "name", "look"}, ...], "fav": [ids], "slots": 8}
POST /api/preset?i=N    apply preset N, returns the full settings JSON
POST /api/preset/save   {"name": "..."}: save the current look; returns the preset list
POST /api/preset/delete?i=N      delete an own preset; returns the preset list
POST /api/preset/fav?i=N&on=1    favorite on (1) or off (0); returns the preset list
POST /api/update?size=BYTES      firmware.bin as a multipart upload with the header X-Guitar: 1
```

**Settings > Diagnostics** shows a live oscilloscope of the guitar input, DC level, peak-to-peak, RMS, measured sample rate, samples near the ADC's digital rails, and samples outside the calibrated accuracy range. **At the rail** means samples are within 8 raw counts of the ADC's minimum or maximum code. **Out of range** means samples are outside the range Espressif specifies as accurate at 11 dB (ESP32: 150–2450 mV, ESP32-S3: 0–3100 mV); it does not by itself mean clipping. The status is one of Good, No signal, Near the limit, Too loud, No input circuit, or Not running.

It also shows why the board last restarted, the uptime, and free memory (now and the lowest since boot). A red restart reason means the last restart was not normal: **crash** (panic), **watchdog** (`loop()` or the audio task stopped running for 8 s) or **supply dip (brownout)**, which is often the LED power supply sagging at high brightness. After such a restart the Settings tab gets a red dot. The same reason is printed at boot (`Last reset: ...`) and in the 5 s serial heartbeat (`rst=...`).

USB serial commands (one per line; 115200 baud on the DevKit, any rate on the XIAO's native USB), for configuring and monitoring the guitar input without Wi-Fi:

```text
{json}   apply settings, same format as POST /api/config (saved immediately)
cfg      print current settings
presets  list the presets, own ones included; * = favorite
preset N apply preset N (deferred save, like the web page)
leds     print the LED buffer as hex, LED 0 first
feat     audio features: level, dB, noise gate in use, measured noise floor, onset, attacks,
         pitch (note, cents, confidence), low/mid/high bands, DSP CPU %
tempo    tempo found in the playing
adc      guitar input statistics
scope    latest 512 raw ADC samples
pull up|down|off  weak internal pull on the input pin, to test the ADC with nothing
         connected: up reads ~3.15 V on the XIAO, down 0 V (GPIO34 has no pulls)
adcrestart  restart the guitar input ADC from the audio task, as after read failures
hit [N]  synthetic hard pick on MIDI note N (default 52 = E3), ringing for 1 s,
         to try audio effects without a guitar
button down|up  simulate the mode button: down switches the pin's pull-up to a
         pull-down so it reads like a pressed button
wifi     access point name, on or off, and whether the password is the default
wifi on|off  switch Wi-Fi now
wifi password X  change the Wi-Fi password to X, then restart
wifi reset  back to the default password, then restart
wdtest   stall loop() to test the watchdog: the board restarts after 8 s and the
         next boot reports reset reason task_wdt
```

Firmware notes:

- The PlatformIO platform is pinned to `espressif32@6.5.0` (Arduino-ESP32 2.0.14, IDF 4.4). Later platforms move to Arduino-ESP32 3.x / IDF 5, where the legacy ADC, I2S-ADC and `esp_adc_cal` drivers that `AudioInput.cpp` uses are deprecated and clash with the new drivers. Update the platform only together with a port of `AudioInput.cpp`. ArduinoJson is pinned to 7.4.3.
- Task watchdog: `loop()` and the audio task are watched with an 8 s period (longer than the web server's worst-case 5 s wait for a slow client). If either stops running, the board restarts and reports reset reason `task_wdt`. The core feeds the watchdog before each `loop()` call; the audio task feeds it once per DMA read (at most 100 ms plus an ADC restart).
- The audio task owns the ADC: it starts the ADC itself and is the only task that stops or restarts it. The IDF's ADC lock is a mutex taken on start and given back on stop, so stopping from the audio task an ADC that `setup()` started failed an assertion and rebooted the board (seen on the XIAO as reset reason `panic` in `adc_digi_stop`). When reads keep timing out, the task restarts the ADC and counts it: on the XIAO after two 40 ms timeouts (~0.1 s without audio), on the DevKit after three of 100 ms (~0.3 s). The count is in the `adc` command, the heartbeat (`restarts=`) and the Diagnostics section (**input restarts**). On the XIAO the cause is writing to flash: 20 settings saves 0.1 s apart stalled the ADC 3 times. A flash write stops both cores, sometimes for longer than the ~16 ms of samples the ADC driver's DMA buffers hold. So an occasional restart right after a save is normal. Larger buffers would avoid it but delay every pick.
- FastLED is pinned to 3.7.8. FastLED 3.10.x does not detect the ESP32 RMT driver on Arduino-ESP32 core 2.0.x and falls back to a blocking bit-bang driver that flickers with Wi-Fi active.
- Partitions: the XIAO uses the board's `default_8MB.csv` (two 3.2 MB app slots); the DevKit uses `min_spiffs.csv` (two 1.9 MB app slots). Updates over Wi-Fi need the second slot.
- On the XIAO ESP32S3, guitar input uses the ADC digital controller with DMA (the S3 has no I2S ADC mode), so sample timing is set by hardware. Measured on the XIAO:
  - Oversampling: the ADC runs at ~80.6 kHz and each group of 5 results is averaged, giving ~16.13 kHz. Averaging N samples lowers the ADC's own (white) noise by 10·log10(N) dB. Measured with the guitar connected and the strings quiet: raw input noise -46.1 dB RMS with pairs at 32 kHz (as on the DevKit), -50.3 dB with groups of 4 at 64 kHz, -51.8 dB with groups of 5. The S3 maximum is 83.3 kHz, so 5 is the most that keeps ~16 kHz.
  - The true output rate is ~16.13 kHz: the digital controller clock is 2.5 MHz and the driver rounds the interval down, so 80000 requested gives 2.5 MHz / 31 = 80645 Hz, divided by 5 = 16129 Hz (measured 16127–16128 Hz).
  - Each DMA result is 4 bytes carrying the ADC unit and channel; results from any other channel are dropped. A group of 5 can straddle two reads, so a partial group is carried over.
  - The S3 ADC saturates at ~3.15 V (internal pull-up reads raw 4095). Around the 1.65 V bias that gives ~1.45 V of upward swing instead of ~0.8 V on the DevKit. Full scale is that swing, so the same signal reads a few dB lower than on the DevKit: run **Measure** again after switching boards if you use a manual gate.
  - With no input connected the pin reads 0 V.
- The XIAO's serial port is its native USB. Its TX timeout is 0 with a 4 KB TX buffer: with a host attached but no terminal open, output is dropped instead of stalling `loop()` for 100 ms per print.
- Uploading to the XIAO uses esptool's ROM loader (`--no-stub`): on this Mac the stub loader stops answering over native USB ("No serial data received").
- On the ESP32 DevKit, guitar input uses the I2S peripheral in built-in ADC mode with DMA, so sample timing is set by hardware. Measured on the DevKit:
  - The I2S clock divider is 8 bits and wraps below ~19.6 kHz (16 kHz requested gives ~89 kHz). I2S runs at 32 kHz and sample pairs are averaged to 16 kHz.
  - Samples arrive swapped in pairs; pair averaging cancels this.
  - Data is not inverted.
  - The true output rate is ~15.94 kHz (32000 × 255/256 ÷ 2). DSP must use the measured `sampleRate`, not the nominal 16 kHz.
  - Changing the I2S ADC channel at runtime hangs the driver. The channel is fixed at boot.
  - A DMA read has a 100 ms timeout. After three consecutive read failures the task reinstalls I2S/ADC and resets its DC filter state. If reinstallation fails, it waits 250 ms before retrying. The input is reported as not running when no fresh 250 ms statistics window has arrived for 750 ms.
  - Rail counts and accurate-range counts are separate. The 11 dB accurate-range limits are derived from the chip's ADC calibration; only samples near raw codes 0 and 4095 count as ADC-rail events.
  - Noise-floor calibration uses the maximum RMS dB across eight 250 ms windows, adds a 10 dB margin for the noise gate, and adjusts full scale if needed to preserve at least a 6 dB gate-to-full-scale range.

---

# Audio Analysis (Phases 2-4)

```text
AudioInput (guitar circuit -> ADC DMA on D0 / GPIO34)  ->  DC removal
   -> AudioDsp -> AudioAnalyzer:
        EnvelopeDetector -> dB -> 0..1 level          (Phase 2)
        AttackDetector   -> attack events             (Phase 3)
        PitchDetector    -> YIN estimate every 16 ms  (Phase 4)
        PitchTracker     -> steady note, cents, hold  (Phase 4)
   -> AudioFeatures -> EffectEngine
```

The DSP classes live in `lib/dsp/` as plain C++ (no Arduino). `AudioAnalyzer` holds the whole chain, so the ESP32 and the host unit tests run exactly the same code; `src/AudioDsp` is a thin wrapper that adds thread-safe snapshots and CPU timing.

## Phase 2: VU level

- The level (and pitch) path first goes through a 2 kHz low-pass (2nd-order Butterworth, `lib/dsp/Biquad.h`). Most of the ESP32 ADC's noise is above 2 kHz: on the XIAO ~80% of the noise power, while the guitar's fundamentals end at 1319 Hz (E6, 24th fret). On recorded board noise it removes ~7 dB of noise (4th order would add only 0.3 dB); a plucked note loses < 0.1 dB at E2 and ~1.5 dB at E5 (upper harmonics), ~3.5 dB at E6, so every note ends up further above the noise. The attack detector keeps the full band, since the pick click is in the high frequencies.
- Peak envelope of the DC-free signal: 2 ms attack, configurable release (default 120 ms).
- Converted to dB relative to the clean swing above the 1.65V bias (0.8V), then mapped linearly in dB from the **noise gate** (level 0, default -45 dB) to **full scale** (level 1, default -6 dB). dB mapping makes LED steps feel even from soft to hard playing.

### Automatic noise gate

`lib/dsp/NoiseFloor` learns how loud the input is when nothing is played, so the gate follows the noise without a manual calibration (another cable, USB or battery power, Wi-Fi load):

- The noise level is the peak of the VU envelope over the last second. When it drops below the estimate, the estimate follows within ~0.3 s.
- The estimate rises (3 dB/s, 1 dB/s when more than 10 dB away) only while the input looks like noise: steady (within 3 dB over the last second, with less than 0.8 dB between the window's two halves), no attack for 1 s and no pitch. A ringing note, a note fading into the noise, a ringing chord or picking never qualifies, so playing does not raise the gate.
- Gate = estimate + 5 dB, at most 6 dB below full scale. The estimate starts at -25 dB, so the gate is closed at boot and settles onto the noise within about a second.
- The estimate is kept up to date with the automatic gate off too, and printed by `feat` (`noise=`).
- Measured on the XIAO with the buffer connected: before the low-pass and 5x oversampling the noise envelope peaked at ~-44 dB without the guitar and ~-40 dB with it (automatic gate ~-39 / -35 dB); with both, ~-52 dB with the guitar connected (gate ~-45 dB). Level stays 0 and no attacks fire while idle, and the DSP CPU load stays ~7% (~20% when a manual gate sits below the noise and YIN runs on it).

## Phase 3: Attack detection

A guitar note is a stack of harmonics, and re-picking a ringing string often barely changes the overall level. High notes keep their own harmonics in the high frequencies, so "high frequencies went up" is not reliable either. What every attack does have is a part that cannot be predicted from the vibration just before it: the pick click, scrape noise, or a new pitch.

- An adaptive linear predictor (NLMS, 24 taps) learns the current note's harmonic mix and cancels it. Its prediction residual stays small on a ringing note and jumps on an attack.
- Two smooth envelopes are checked every 4 ms: the residual (catches re-picks in any register) and the broadband level (attacks from silence, palm mutes).
- Onset value = how much either rose over the last 12 ms. It is large only on the rising edge, so the detector re-arms quickly for fast picking, while ringing notes, slides and vibrato change far less than 1 dB per 12 ms.
- Fires above the **attack threshold** (default 6 dB) when the level is above the noise gate; re-arms below a third of the threshold; 60 ms refractory period. Attack strength = level at the attack.
- Envelopes, not raw per-hop energy: a 4 ms hop is shorter than one period of low E (12 ms), so raw energy swings several dB with wave phase and re-triggers on a single note.

## Phase 4: Pitch detection

Real notes are stacks of harmonics, and on low strings the 2nd or 3rd harmonic is often louder than the fundamental. A "strongest FFT peak" detector would then report the note an octave or more too high. **YIN** instead finds the shortest lag at which the whole waveform repeats. Each harmonic repeats sooner on its own, but their sum only repeats at the true period, so YIN reports the played note even with a weak or missing fundamental.

`PitchDetector` (YIN), every 16 ms on the latest ~38 ms of signal:

1. difference function over a 384-sample (24 ms) window, lags for 70-1400 Hz (drop D up to the 24th fret on high E)
2. cumulative mean normalization (no false dips at tiny lags)
3. first lag whose normalized difference dips below the threshold, walked down to its minimum
4. parabolic interpolation for sub-sample precision

The normalized difference at that lag is the aperiodicity: 1 - aperiodicity is the confidence. The **pitch confidence** setting (default 85%) is the YIN threshold. YIN only runs while the level is above the noise gate.

`PitchTracker` turns raw estimates into a steady note for the LEDs:

- moves of up to 1 semitone per frame (vibrato, bends, slides) are followed with light smoothing (25 ms)
- a bigger jump (new note, or a one-frame glitch in a pick transient) must agree over 2 frames before it is accepted
- the reported note has 15 cents of hysteresis: it changes only when the pitch is more than 65 cents away, so an out-of-tune note or a wobble across a boundary does not flicker
- when estimates stop (decay, noise), the last note is held for 150 ms
- outputs: valid, continuous MIDI pitch, steady note, cents, frequency, confidence (readme `PitchState`)

Effects color by the steady note. Pitch is confirmed ~30-60 ms after the pick that starts a note, so when a new note is confirmed within 150 ms of an attack, the ripple, comet or flash that attack spawned is recolored to the new note.

Measured:

| | Result |
|---|---|
| Host tests, open strings and chromatic E2-E5 | correct note, within 0.1 cents on clean tones |
| Host tests, weak or missing fundamental | correct note, no octave errors |
| Host tests, stiff strings (inharmonicity 1e-4) | correct note, reads up to ~7 cents sharp right after the pick, settling to ~1 cent: the sharp overtones are strongest early. 2e-4: up to ~13 cents |
| Board, time to show a new note | median 43 ms, 90% within 67 ms (target < 100 ms) |
| Board, manual notes E2-E6 at soft and hard pick | 20/20 correct |
| Board, audio task CPU (all DSP) | ~19% of one core (YIN unrolled into 4 accumulators, -O2) |

Two notes ringing at once (a chord, or a previous string still ringing) are out of scope: the tracker reports one of the played notes or holds the last one, and never invents a third.

## Host unit tests

```text
pio test -e native
```

`test/test_dsp` plays scripted guitar parts through `PluckSynth` with ADC noise and hum, and checks them through the firmware's `AudioAnalyzer` (low-pass, envelope, attack detector):

- silence: level 0, no attacks
- soft pick gives a low level, hard pick a high level; harder pick gives a stronger attack
- 8 different notes and strengths: exactly one attack each, within 12 ms
- re-picking a ringing string, fast picking every 100 ms (E3, E4, E5)
- a second string picked while the first rings
- sustained note, slide, vibrato: no extra attacks
- level falls within 0.8 s of muting

`test/test_pitch` runs the same way through `AudioAnalyzer`:

- open strings, chromatic E2-E5, top of the neck up to E6
- weak fundamental (1st harmonic at 10%) and missing fundamental: no octave errors
- stiff strings (inharmonicity 1e-4 and 2e-4)
- notes 40 cents sharp or flat keep their name
- loud noise: no pitch
- latency from silence < 100 ms, note change < 90 ms with no wrong notes in between
- vibrato: no note flicker; slide: notes in order
- two strings ringing: no invented notes
- pitch drops after muting

`test/test_gate` checks the automatic noise gate through `AudioAnalyzer`, with the XIAO's sample rate and noise level:

- the gate starts closed and settles 2-8 dB above the noise peaks; noise gives no level and no attacks
- louder noise (+6 dB): no level or attacks 3 s later; quieter noise (-12 dB): the gate follows within 2 s
- a soft melody ~13 dB above the noise: every attack detected, the gate does not rise
- a low E left to ring for 8 s, and a ringing power chord: the gate does not rise
- with the automatic gate off, the manual gate is used
- the 2 kHz low-pass lowers white ADC noise by more than 4 dB in the level path, and every note from E2 to E6 stands further above the noise than without it (peak loss under 2 dB up to E5)

`test/test_bands` checks the low, mid and high bands: noise lights none of them, 110 / 500 / 2500 Hz each light only their own, a low string gives more low than a high string, the pick is brighter than the ringing note, and a harder pick raises all three.

`test/test_tempo` checks the tempo with uneven timing: quarter and eighth notes, left-out notes, a tempo change, free playing (no tempo), beats in time, and forgetting it after playing stops.

`test/test_control` checks the timer behind the silence effect and Wi-Fi switch-off, and the order in which the mode button goes through presets.

GitHub Actions (`.github/workflows/build.yml`) runs these tests and builds the firmware for both boards on every push to `main`.

## Phase 2-4 test procedure (with the guitar)

1. With **Filter noise automatically** on, keep the strings muted for a second: the level meter should stay empty and Note (in Diagnostics) should show "–". (Or switch it off and press **Measure** for a fixed gate: it measures the noise, applies and saves the gate and full scale, with the automatic gate off. You can still adjust the gate manually afterward.)
2. Play softly, then hard. Soft playing should light a few LEDs (VU meter effect), hard playing most of them. Adjust full scale so your hardest playing just reaches the top.
3. Pick single notes: the attack dot should flash once per pick. Let a note ring: no extra flashes. If picks are missed, lower the attack threshold; if a ringing note flashes, raise it.
4. Fast picking on one string: one flash per pick.
5. Play each open string and compare the Pitch readout with a tuner app: same note, cents within a few cents (a little sharp right after the pick on wound strings is normal).
6. Play single fretted notes up the neck: the readout follows without flickering. Slow vibrato should not change the note. If notes drop out on soft playing, lower pitch confidence a little; if the readout jumps around on messy notes, raise it.

---

# Phase 1 Analog Circuit

Unity-gain MCP6022 buffer on a single 3.3V supply, biased at 1.65V.

```text
Bias (1.65 V)                           Supply

3.3V --[100k]--+--[100k]-- GND          3.3V --+-- MCP6022 pin 8 (VDD)
               |                               |
             VBIAS                           100nF   (close to pin 8)
               |                               |
            [10uF]                            GND --- MCP6022 pin 4 (VSS)
               |
              GND

Input buffer (op-amp A)

Guitar tip --[100nF]--+--[100k]-- pin 3 (+IN A)
                      |
                   [2.2M]                pin 2 (-IN A) ---- pin 1 (OUT A)
                      |
                    VBIAS

pin 1 (OUT A) --[1k]--+-- XIAO D0  (DevKit: GPIO34)
                      |
                   [22nF]
                      |
                     GND

Unused op-amp B:  pin 5 (+IN B) -- VBIAS,   pin 6 (-IN B) -- pin 7 (OUT B)
Guitar sleeve:    GND (common with ESP32 GND)
```

MCP6022-I/P pinout (DIP-8, notch at the top, pin 1 top-left):

```text
OUT A  1 +--U--+ 8  VDD
-IN A  2 |     | 7  OUT B
+IN A  3 |     | 6  -IN B
VSS    4 +-----+ 5  +IN B
```

Pin-by-pin wiring. Both op-amps must be wired; do not leave op-amp B floating.

| Pin | Name | Connect to |
|---|---|---|
| 1 | OUT A | Pin 2 directly, and through the **1kΩ** resistor to the guitar input pin, XIAO D0 or DevKit GPIO34 (22nF from that pin to GND). Never wire pin 1 straight to the ADC pin |
| 2 | -IN A | Pin 1 (voltage follower) |
| 3 | +IN A | Guitar signal after the 100nF coupling capacitor and 100kΩ series resistor; 2.2MΩ from this node to VBIAS |
| 4 | VSS | GND |
| 5 | +IN B | VBIAS (1.65V) |
| 6 | -IN B | Pin 7 |
| 7 | OUT B | Pin 6 only. No connection to the ESP32 or the signal path |
| 8 | VDD | 3.3V, with 100nF to GND right at the pin |

Op-amp B is not part of the audio path. It is parked as a follower at VBIAS so its inputs and output sit in a defined, stable state.

| Part | Role |
|---|---|
| 100nF input capacitor | AC coupling: blocks DC, passes audio (corner ~0.7 Hz with 2.2MΩ) |
| 2.2MΩ to VBIAS | Holds the input at 1.65V; the load the pickups see (with the amp's 1MΩ in parallel, ~690kΩ total) |
| 100kΩ series | Limits current into the op-amp's input protection diodes if a very hot signal exceeds the rails |
| 100kΩ + 100kΩ + 10µF | 1.65V bias, filtered (corner ~0.3 Hz) so Wi-Fi noise on the 3.3V rail stays out of the signal |
| MCP6022 A | Unity-gain buffer: high impedance in, low impedance out to the ADC |
| 1kΩ + 22nF | Anti-aliasing low-pass at ~7 kHz and a charge reservoir for the ADC. The 1kΩ also keeps the 22nF from loading the op-amp output directly (prevents ringing) |
| 100nF at pin 8 | Op-amp supply decoupling |
| MCP6022 B | Unused; parked as a follower at VBIAS so it cannot oscillate |

Signal tap for testing: guitar into a Y splitter, one branch to the amp, the other to a 6.35 mm jack on the breadboard.

Headroom: the ESP32 ADC is accurate from about 0.15V to 2.45V at 11 dB attenuation, so the 1.65V bias allows about 0.8V of clean swing upward. Passive pickups usually stay inside that at unity gain. Add gain only if the measured signal is small (see Phase 1 test procedure): replace the follower link with a non-inverting stage whose gain resistor returns to VBIAS through a capacitor, so DC gain stays 1.

If the amp hums when the circuit is connected, it is likely a ground loop through USB. Run the ESP32 from a power bank or a laptop on battery.

Do not connect a potentially negative guitar signal directly to the ESP32.

## Perfboard builds (3D view)

Two hand-wired layouts of the same circuit, both checked against the netlist and for part collisions. Files are in `hardware/perfboard/`:

| Layout | Board | 3D view | Drawings |
|---|---|---|---|
| Compact | 9 × 9 holes, 22.9 mm square; the terminals overhang the sides by ~1.3 mm | `compact_3d.html` | `compact_top.svg`, `compact_bottom.svg` |
| Strip | 20 × 80 mm board, 6 × 28 holes; uses rows 28–12, rows 1–10 stay free (cut between 9 and 10 if you want it shorter) | `strip_3d.html` | `strip_top.svg`, `strip_bottom.svg` |

`*_top.svg` is the component side, `*_bottom.svg` the solder side (wire bridges, mirrored). The strip drawings show the whole 20 × 80 mm board to scale, including the mounting holes and the oval pads at both ends. The strip layout names holes the way they are printed on that board: columns **f–a** (a next to the row numbers) and rows **28–1**, held with row 28 at the top (e.g. U1 pin 1 = `e25`). The compact layout uses (column, row) numbers.

Opening the 3D view: serve the folder locally and open the page in a browser. Run from the repository root:

```bash
python3 -m http.server 8765 --bind 127.0.0.1 --directory hardware/perfboard
```

Then open <http://127.0.0.1:8765/compact_3d.html> or <http://127.0.0.1:8765/strip_3d.html>. The **9×9 kompakt / 20×80 şerit** switch at the top of the side panel jumps between the two. Stop the server with Ctrl+C. The page loads Three.js from cdn.jsdelivr.net, so it needs an internet connection. GitHub only shows the HTML source, not the 3D view.

In the 3D view: drag to rotate, scroll to zoom, right-drag to pan. The page labels are Turkish:

| Button | Function |
|---|---|
| **3B / Üst / Alt (lehim)** | Iso, top and bottom (solder side, as seen when the board is flipped) views |
| **Etiketler** | Part labels on/off |
| **Koordinat** | Hole coordinates on/off (on by default for the strip) |
| **Net renkleri** | Colour wires by net |
| **Döndür** | Auto-rotate |

Click a part in the scene (from above, or its solder joint from below) or a row in the side tables to highlight it. Its holes are also ringed on the solder side, and the **Alt (lehim)** view names each one (e.g. `1 · e25` for U1 pin 1), so you can find them with the board flipped.

Regenerating after a layout change in `make_perfboard.py`:

```bash
python3 hardware/perfboard/make_perfboard.py
```

```bash
python3 hardware/perfboard/render_3d.py
```

The first command checks every layout (netlist, part collisions, leads under other parts' bodies) and writes the SVGs; the second refuses to run if a layout has errors and rewrites `compact_3d.html` and `strip_3d.html` (`render_3d.py strip` renders only one).

## Guitar input monitoring

Open **Settings > Diagnostics** (guitar input D0 / GPIO1, on the DevKit GPIO34) to view the live waveform, bias voltage, RMS level, sample rate and ADC range indicators. With the analog buffer connected and no strings playing, the DC level should sit near 1.65 V. Play a string to confirm the waveform and audio meter respond. **Measure** in Settings > Guitar sensitivity > Fine tuning sets the noise gate from eight quiet input windows.

Readings are also available over USB serial with the `adc` and `scope` commands.

---

# Testing Strategy

Each phase must have an independent test.

Examples:

### LED test

```text
Rainbow -> Red -> Green -> Blue -> Off
```

### ADC test

Display:

```text
min
max
average
RMS
```

### VU test

Print:

```text
level=0.72
```

and display corresponding LED count.

### Pitch test

Print:

```text
frequency=110.3 Hz
note=A2
confidence=0.91
cents=+4
```

### Attack test

Print:

```text
ATTACK strength=0.83
```

This makes debugging much easier than debugging the full system at once.

---

# Performance Targets

Initial targets:

- Audio sample rate: 8-16 kHz
- 16 WS2812 LEDs
- Pitch detection latency target: <100 ms
- LED animation target: 30-60 FPS
- Stable operation without audio dropouts
- No audible impact on the guitar's normal output

These are targets, not absolute requirements. Optimize based on measured behavior.

---

# Future Features

Possible future additions:

- Bluetooth configuration
- Mobile app
- Saving several note color palettes (one can be edited on the page)
- MIDI output
- Synchronization with an external metronome
- Battery level display
- Accelerometer/IMU for motion-reactive effects
- Ambient microphone mode
- Multiple pickup/input modes

---

# Recommended Development Order

Do not implement everything at once.

Follow this order:

```text
ESP32
  ↓
16 LEDs
  ↓
Guitar ADC
  ↓
VU Meter
  ↓
Attack Detection
  ↓
Pitch Detection
  ↓
Pitch Direction
  ↓
Frequency Analysis
  ↓
Effect Engine
  ↓
Mode Button
  ↓
Final Guitar Integration
  ↓
Optimization
```

The project should always have a working state after each phase.

---

# Claude Code Instructions

When working on this project:

1. Do not rewrite working hardware code unnecessarily.
2. Implement one phase at a time.
3. Before moving to the next phase, provide a short test procedure.
4. Keep audio acquisition, DSP, and LED rendering modular.
5. Avoid blocking code.
6. Do not introduce external hardware unless it solves a demonstrated problem.
7. Prefer ESP32 internal ADC for the first implementation.
8. Do not introduce ADS1115 for audio.
9. Do not introduce MCP3201 unless there is a demonstrated requirement.
10. Do not introduce PCM1808 or another external audio ADC unless ESP32 ADC performance has been measured and found insufficient.
11. Do not implement chord recognition.
12. Treat single-note pitch detection as the pitch-analysis requirement.
13. Preserve a clean separation between raw audio acquisition and visualization.
14. Make thresholds, sample rate, gain, LED brightness, colors, and effect parameters configurable.
15. Document all hardware assumptions.
16. If a hardware change is required, explain why before changing the architecture.

---

# Definition of Done

The project is considered successful when:

- The guitar plays normally through its amplifier.
- The ESP32 receives a safe version of the guitar signal.
- The 16 WS2812 LEDs operate reliably.
- Guitar volume changes affect the LEDs.
- Pick attacks produce visible reactions.
- Single notes can be detected.
- Rising and falling pitch can trigger directional effects.
- Frequency content can drive additional effects.
- The system remains responsive while audio analysis and LED animation run simultaneously.
- No noticeable degradation of the guitar signal is introduced.
- The complete system can operate reliably inside the DIY guitar.
