# LumaFir hardware guide

The [original GyverTwink build article](https://alexgyver.ru/gyvertwink/) describes a Wemos Mini, addressable LED string, power adapter and connector, with button and sensor options. Its [original circuit drawings](https://github.com/AlexGyver/GyverTwink/tree/main/schemes) are by AlexGyver. The upstream repository publishes an MIT software license and the drawing files have no separate reuse statement. The diagrams below are independently drawn for the LumaFir signal configuration.

## Parts list

| Part | Specification |
| --- | --- |
| Controller | Wemos/LOLIN D1 mini with verified 4 MiB Flash, or a NodeMCU ESP8266 development board for an unverified port with the same signal GPIO. |
| Pixels | Individually addressable LEDs compatible with your selected FastLED chipset and color order. Start with the project’s WS2812 timing profile and check the strip vendor’s specification. Confirm standalone pixel vs grouped addressing. |
| LED power | Certified, enclosed low-voltage DC supply at the exact voltage required by the string. Size continuous current and distribution for worst-case load. |
| Cable and connectors | DC wire with verified ampacity and voltage drop, polarized connectors rated for the measured current, strain relief and enclosure. |
| Branch protection | Fuse holders and suitably rated DC fuses to protect each wire/connector branch. Place near the source or distribution point. |
| USB and tools | USB data cable, multimeter, insulated connectors or soldering tools, heat-shrink. |
| Optional signal parts | Appropriate 3.3 V-input logic buffer such as a 5 V-powered 74AHCT125 for compatible 5 V data, decoupling at the buffer and series termination if recommended for the pixel wiring. Confirm the particular pixel’s data limits. |
| Optional button | Momentary push button from D3 (GPIO0) to GND, as in the original GyverTwink drawings. Enable it with `#define GT_BUTTON_PIN 0` in `local_config.h` (firmware 0.6.1 or later). Single click: next effect. Double click: on/off. GPIO0 held low at power-up selects programming mode, so do not hold the button while plugging in. |

## D1 mini and NodeMCU wiring

The shipped D1 mini profile uses `GT_LED_PIN 5` (GPIO5, silk label **D1**). The same GPIO is D1 on common ESP8266 NodeMCU boards. Verify your board pinout and build/Flash layout before adopting that board. The [ESP8266 hardware reference](https://docs.espressif.com/projects/esp-techpedia/en/latest/esp-friends/get-started/try-firmware/try-firmware-hardware/esp8266.html) documents 3.3 V module power.

```text
Verified D1 mini                            LED string (DIN → DOUT)
GPIO5 / D1 ── optional logic buffer ──────► DIN on first pixel
GND ─────┬───────────────────────────────── GND
         └───────────────────────────────── LED supply DC −
LED supply DC + ── branch fuse ──────────── rated V+ of string
Board USB ──────────────────────────────── controller power (single source)
D3 / GPIO0 ── push button ───────────────── GND   (optional, GT_BUTTON_PIN 0)
```

```text
NodeMCU ESP8266 design (check your board)     LED string
D1 / GPIO5 ── optional logic buffer ───────► first DIN, follow arrows
GND ─────────┬───────────────────────────── string GND
             └───────────────────────────── LED supply DC −
LED supply DC + ── branch fuse ──────────── string V+
Board USB ──────────────────────────────── controller power (single source)
```

A level shifter shares the same ground. Use only a voltage appropriate for the pixels’ data input. Keep the first data run short, route ground next to data and keep high LED current out of the controller’s ground trace. Board labels vary. Never connect the LED supply to USB VBUS or wire 12 V to ESP power/data pins. For a permanent single-supply installation, use a correctly rated regulator to the board’s documented supply input, following the board’s USB power isolation design. When programming by USB, disconnect the external feed to the board unless its power path explicitly supports both sources. Leave the common ground in place.

## Size the power distribution

1. Use the pixel manufacturer’s maximum per-pixel current, with all channels on, and account for any loads powered by the same source. For an example 5 V part specified at 60 mA per pixel, 395 pixels would demand **23.7 A**, or about 119 W, for the LEDs alone. A different pixel model can draw much less. Verify actual voltage and current on the assembly. Software brightness limits help commissioning and do not replace branch protection.
2. Divide high-current wiring into individually fused branches. Rate connectors, wire and supply for the expected current with appropriate margin and terminal temperature. Choose DC fuse ratings above normal branch current and at or below the rating of the weakest protected wire/connector. Use the transformer or power supply according to its installation and ventilation requirements.
3. Account for round-trip voltage drop with `ΔV = I × R` for both supply and return. Measure at the farthest pixels under load. If voltage falls below the pixel’s operating range, add appropriately sized fused injections from the same supply to power the affected segment. Never parallel positive rails from independent power supplies unless they are designed for it. With separately supplied segments, isolate their positive rails and provide an appropriate shared data reference.
4. Use indoor-rated equipment indoors and follow the equipment’s rating and local electrical requirements. Keep hazardous mains wiring enclosed and separate from low-voltage parts. Use a certified ready-to-use adapter or qualified help for mains installation.

## 12 V pixels and future boards

AlexGyver’s article shows a separate 12 V WS2811 pixel variant. The archive demonstrates a 395-pixel installation using the verified LumaFir timing and color-order profile. LumaFir does not claim generic WS2811 compatibility. If evaluating a 12 V string, confirm exact chipset, input data level, address granularity, supply and current against its datasheet. Confirm output on a short fused sample before using it on a full tree. The 12 V supply goes to the LED power branch only. ESP32-WROOM-32U is a future option without a verified LumaFir target.

## Assemble and test

1. With power off, confirm the polarity and continuity of each branch, DIN arrow direction and absence of shorts. For USB flash/recovery, follow the [installation guide](../INSTALL.md#first-flash) and disconnect any auxiliary board supply.
2. Start with a short strip section or a small current-limited test load, then verify three primary colors at low brightness. Wrong colors indicate color order. Random flicker or resynchronization can indicate a missing common ground, marginal logic levels, signal integrity trouble or a power drop. Start by isolating those causes.
3. Route the string so the physical LED order never changes after calibration. A vertical serpentine works well on a tree, including partial wrap around its circumference. Camera maps preserve the wiring index and measure each physical point, so precise grid spacing is unnecessary.
4. Install [Home Assistant and capture the geometry](../INSTALL.md#calibration). Capture the visible areas from the calibration views. After rearranging the string, repeat calibration.
