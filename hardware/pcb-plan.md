# Guitar input buffer PCB plan

> **Status: early proposal, not the board to build.** The finished boards are `buffer-smd/` and `buffer-tht/`; they and the perfboard layouts follow the circuit in `readme.md` "Phase 1 Analog Circuit". This plan differs from them in two ways:
>
> - **Bias:** here op-amp B buffers the 1.65 V reference (VBIAS_RAW → VBIAS_BUF). On the finished boards R3 (2.2 MΩ) goes straight to the filtered VBIAS node and op-amp B is only parked as a follower, with its output unconnected. Both work: the 2.2 MΩ resistor draws almost no current from the reference.
> - **Part numbers:** the names below are not the ones on the finished boards. Plan → finished: R1 → R2 (100 kΩ series), R2 → R3 (2.2 MΩ), R3 → R1 (1 kΩ), C1 → C3 (100 nF input), C3 → C4 (10 µF), C4 → C1 (100 nF supply). C2, R4 and R5 keep the same values.

## Scope

This is a dedicated analog front-end board for the guitar input circuit shown in `readme.md` and in the breadboard photo. It carries the MCP6022 buffer, 1.65 V bias supply, input coupling, and ADC filter. The ESP32 and RGB LED power circuitry stay off this board so LED current switching does not share the guitar signal path.

The photo is not clear enough to identify every fitted value or connection. This plan therefore follows the project's documented MCP6022 circuit and BOM, not visual guesses about individual breadboard rows.

## Proposed board

- Two-layer FR-4, 1.6 mm thick, 1 oz copper.
- Approximate outline: 50 × 35 mm, with four 3 mm mounting holes inset 3 mm from the corners.
- Through-hole assembly to match the parts already used: DIP-8 MCP6022 socket, axial resistors, and radial capacitors.
- Guitar-input terminal and ESP32 output header on opposite edges. A 3-pin output header is `3V3 / GND / ADC_OUT`; it mates to the ESP32's 3.3 V, GND, and ADC pin: XIAO D0 (DevKit: GPIO34).
- Keep the analog board near the guitar jack and away from the LED strip's 5 V feed and switching loads.

## Schematic connectivity

```text
J1 IN+ (guitar tip) -- C1 100 nF -- R1 100 kΩ --+-- U1 pin 3 (+IN A)
                                          |
                                      R2 2.2 MΩ
                                          |
                                      VBIAS_BUF

U1 pin 1 (OUT A) ---------------- U1 pin 2 (-IN A)
U1 pin 1 -- R3 1 kΩ --+-- J2 ADC_OUT -> XIAO D0 (DevKit: GPIO34)
                       |
                    C2 22 nF
                       |
                      GND

3V3 -- R4 100 kΩ --+-- R5 100 kΩ -- GND
                    |
              VBIAS_RAW -- C3 10 µF -- GND

U1 pin 5 (+IN B) -> VBIAS_RAW
U1 pin 6 (-IN B) -> U1 pin 7 (OUT B) -> VBIAS_BUF
R2 lower end -> VBIAS_BUF
U1 pin 8 (VDD) -> 3V3; C4 100 nF from pin 8 to pin 4 (VSS/GND)
J1 IN− (guitar sleeve) -> GND
```

## Component and connector schedule

| Ref | Value / part | PCB connection |
|---|---|---|
| U1 | MCP6022-I/P, DIP-8 | Pinout and orientation marked on silkscreen; notch toward board top |
| R1 | 100 kΩ | Input series resistor, between C1 and U1 pin 3 |
| R2 | 2.2 MΩ | U1 pin 3 to VBIAS_BUF |
| R3 | 1 kΩ | U1 pin 1 to ADC_OUT; place close to the ADC output connector/filter node |
| R4, R5 | 100 kΩ each | 3V3-to-GND divider, midpoint is VBIAS_RAW |
| C1 | 100 nF film or ceramic | Guitar input AC coupling |
| C2 | 22 nF ceramic | ADC_OUT to GND, after R3 |
| C3 | 10 µF electrolytic | VBIAS_RAW to GND; positive terminal to VBIAS_RAW |
| C4 | 100 nF ceramic | U1 pin 8 to pin 4, immediately beside U1 |
| J1 | 1×2, 3.5 mm screw terminal | IN+ = guitar tip, IN− = guitar sleeve from a panel-mounted mono jack |
| J2 | 1×3, 2.54 mm header | Pin 1 = 3V3, pin 2 = GND, pin 3 = ADC_OUT (XIAO D0, DevKit GPIO34) |
| TP1–TP5 | Test pads | VBIAS_RAW, VBIAS_BUF, U1_OUT, ADC_OUT, GND |

Use the MCP6022 DIP-8 pin numbering from the notch: 1 OUT A, 2 −IN A, 3 +IN A, 4 VSS, 5 +IN B, 6 −IN B, 7 OUT B, 8 VDD. The second amplifier buffers the divider reference: pin 5 senses the filtered VBIAS_RAW node, pin 6 is fed back from pin 7, and pin 7 creates the separate VBIAS_BUF net. Keep C3 on VBIAS_RAW; do not place the 10 µF capacitor directly on the op-amp output. Microchip notes that capacitive loads can compromise op-amp stability, especially in a unity-gain configuration. [MCP602x datasheet](https://ww1.microchip.com/downloads/en/devicedoc/20001685e.pdf)

## Placement and routing

```text
  GUITAR INPUT EDGE                                     ESP32 EDGE
  ┌────────────────────────────────────────────────────────────┐
  │ J1  C1  R1/R2       U1 MCP6022       R3   C2     J2        │
  │                  ┌─────────────┐                 3V3       │
  │ R4/R5 C3         │             │                 GND       │
  │                  └─────────────┘                 ADC_OUT   │
  │                         C4                                  │
  └────────────────────────────────────────────────────────────┘
```

- Put J1, C1, and R1 together at the input edge. Use short twisted-pair leads from the panel-mounted jack to J1. Keep the high-impedance U1 pin 3 / R2 / VBIAS_BUF trace short and away from ADC_OUT and the board edge.
- Place U1 centrally. Keep the pin 1-to-pin 2 feedback link short and direct.
- Place R3 and C2 beside J2. The ADC_OUT node is the junction after R3; do not connect the ESP32 ADC pin to U1 pin 1 directly.
- Place C4 right beside U1 pins 8 and 4. Keep its supply and ground connections short.
- Place R4, R5, and C3 together. Route VBIAS_RAW only to C3 and U1 pin 5. Route the low-impedance VBIAS_BUF output from pin 7 to R2. Do not join these two nets elsewhere; keep LED data and LED supply current away from both.
- Use a continuous bottom GND plane. Join jack sleeve, ESP32 ground, C2/C3/C4 returns, and the MCP6022 ground there. Do not split the analog ground plane; keep high-current LED returns physically off this board.
- Use short 0.3 mm (12 mil) signal traces and at least 0.5 mm (20 mil) for 3V3/GND distribution. Use wider traces if the board manufacturer requires it. This circuit draws little current; noise isolation and short analog paths matter more than current capacity.

## Assembly checks before connecting the ESP32

1. With power off, verify no short between 3V3 and GND; check continuity from J1 sleeve to J2 GND.
2. Power from the ESP32's 3.3 V rail only. Measure approximately 1.65 V at TP1/VBIAS_RAW, TP2/VBIAS_BUF, and 3.3 V at U1 pin 8.
3. Confirm U1 pin 1 and pin 2 are connected, and pins 6 and 7 are connected. Verify the DIP-8 notch/orientation before fitting the IC.
4. With no guitar connected, expect ADC_OUT near VBIAS and no signal. With the guitar connected, ADC_OUT should remain within the ESP32 ADC's useful input range.
5. Connect J2 ADC_OUT to the ADC pin (XIAO D0, DevKit GPIO34) only after these checks. Never connect the guitar signal directly to an ESP32 pin.

## Manufacturing handoff

This file is the reviewed circuit and placement plan, not a set of Gerber files. Before fabrication, capture the schematic and footprints in KiCad (or the chosen EDA tool), run electrical-rule and board-rule checks, verify the physical jack/header footprints against the actual parts, and export Gerbers plus drill files. Confirm the exact MCP6022 package, jack model, hole locations, and board outline against the enclosure before ordering.
