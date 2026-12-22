# Guitar input buffer, through-hole (35.6 × 19.4 mm)

Hand-soldered version using the parts already on hand. Same circuit, reference
designators and netlist as the perfboard and `../buffer-smd`.

```bash
python3 make_pcb_tht.py
```

Outputs in `out/`: `guitar_buffer_tht_gerbers.zip` (upload to the PCB maker,
PCB only, no assembly), `parts_list.csv`, `preview_top.svg`.

Board: 2 layers, 1.6 mm. Top = parts, silkscreen values and signal tracks.
Bottom = solid GND plane; GND leads connect through thermal-relief spokes so
they solder like the other pads.

| Ref | Value | Package |
|---|---|---|
| U1 | MCP6022-I/P | DIP-8, notch up, pin 1 at the dot |
| R1 | 1k | axial, 7.62 mm pitch |
| R2, R4, R5 | 100k | axial, 7.62 mm pitch |
| R3 | 2.2M | axial, 7.62 mm pitch |
| C1, C3 | 100nF | disc, 5.08 mm pitch |
| C2 | 22nF | disc, 5.08 mm pitch |
| C4 | 10µF | radial electrolytic, 2.5 mm pitch, + toward the + mark |

Wire pads (1.0 mm holes): TIP and GND on the left go to the guitar jack;
OUT → XIAO D0 (DevKit: GPIO34), 3V3 → ESP32 3V3, GND → ESP32 GND on the right.

Before connecting the ESP32: no short between 3V3 and GND; with 3.3 V applied,
pin 8 ≈ 3.3 V, pin 5 and OUT ≈ 1.65 V.
