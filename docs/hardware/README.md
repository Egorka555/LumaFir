# Build the LumaFir garland

This guide shows how to build the controller and connect it to an addressable LED string. It follows the wiring of AlexGyver's [GyverTwink](https://alexgyver.ru/gyvertwink/) (a D1 mini, a power adapter, data on D1 and an optional button on D3), so a GyverTwink garland runs LumaFir without rewiring. The drawings below are LumaFir's own.

You need basic soldering: tinning wires and soldering them to the pins of a small board. Plan about an hour.

- [Parts](#parts)
- [Which wiring diagram](#which-wiring-diagram)
- [Step by step](#step-by-step)
- [Power: how big a supply](#power-how-big-a-supply)
- [First test](#first-test)
- [Troubleshooting](#troubleshooting)

## Parts

| Part | What to buy | Notes |
| --- | --- | --- |
| Controller | **Wemos / LOLIN D1 mini** (ESP8266, 4 MB flash) | Clones work. The version with a CH340 USB chip is the most common. |
| LED string | Addressable LEDs: **WS2812B** (5 V) or **WS2811** (5 V or 12 V) "pixel string" or strip | 50–500 LEDs. The reference tree has 395. Note the voltage written on the string. |
| Power supply | A closed, certified adapter **at the voltage of the string** | Current: see [Power](#power-how-big-a-supply). |
| DC-DC converter | Only for a **12 V** string: a small step-down module to 5 V (for example MP1584 or LM2596, set to 5.0 V) | Powers the D1 mini from the 12 V supply. |
| Resistor | 220–470 Ω, ¼ W (330 Ω is typical) | In the data line, close to the D1 mini. |
| Capacitor | 1000 µF electrolytic, ≥10 V for 5 V, ≥25 V for 12 V | Across the supply where it enters the string. Mind the polarity. |
| Fuse | Inline fuse holder and a fuse rated below what the thinnest wire can carry | Recommended for any supply above 3 A. |
| Button (optional) | Any momentary push button | Next effect, on/off, pairing. |
| Wires and connectors | 0.75–1.5 mm² (18–16 AWG) for power, thin wire for data and button; a DC jack or terminal block; heat-shrink | Use connectors that fit the string's input plug. |
| Tools | Soldering iron, solder, wire stripper, multimeter, a USB **data** cable | |

## Which wiring diagram

Look at the voltage printed on the LED string or its packaging.

### 5 V string (WS2812B, 5 V WS2811)

![Wiring for a 5 V LED string](../images/wiring-5v.svg)

### 12 V string (12 V WS2811)

The D1 mini cannot take 12 V. A step-down converter makes 5 V for the board from the same supply.

![Wiring for a 12 V LED string](../images/wiring-12v.svg)

### Connections in words

| From | To | Wire |
| --- | --- | --- |
| Supply **+** | through the fuse to the string's **+5V / +12V** (red wire on most strings) | thick |
| Supply **−** | string **GND** (white or black wire) | thick |
| D1 mini **5V** | supply **+** (5 V string) or converter **OUT+** (12 V string) | thin |
| D1 mini **G** | supply **−** (common ground) | thin |
| D1 mini **D1** | through the 330 Ω resistor to the string's **DIN** (green wire on most strings) | thin |
| D1 mini **D3** | button | thin |
| button, other leg | D1 mini **G** | thin |
| 1000 µF capacitor | across **+** and **−** where power enters the string, **−** stripe to GND | |

Pin names: D1 = GPIO5 (LED data), D3 = GPIO0 (button), G = ground, 5V = the board's 5 V input.

## Step by step

1. **Find the input end of the string.** Strings have arrows printed on them or on each pixel, or labels **DIN** (in) and **DOUT** (out). Data must enter at **DIN**; the arrows point away from it. Many strings have a connector on each end: use the one on the input side.
2. **Identify the three wires** with a multimeter or the markings: **+** (5 V or 12 V), **GND**, **DIN**. Colours differ between makers; trust the markings on the pixel or strip, not the colours.
3. **Flash the D1 mini first** ([install guide, step 2](../INSTALL.md#2-flash-the-firmware)), before soldering. A board that cannot be flashed is easier to swap now.
4. **Solder the resistor** to the D1 pin of the D1 mini, keep it short, and put heat-shrink over it. Solder the data wire to the other end of the resistor.
5. **Solder the ground and 5 V wires** to the board's **G** and **5V** pins. For a 12 V string, set the converter to 5.0 V with the multimeter **before** connecting it to the board.
6. **Optional button:** two wires from **D3** and **G** to the button.
7. **Power wiring:** connect the supply's **+** through the fuse to the string's **+**, and **−** to the string's **GND**. Use the thick wire. Solder the capacitor across **+** and **−** at the string's input, with the **−** stripe on GND.
8. **Join the controller:** board **G** to the supply **−**, board **5V** to the supply **+** (5 V) or to the converter output (12 V), the data wire to the string's **DIN**. The ground connection is essential: without a common ground the LEDs flicker or stay dark.
9. **Insulate** every joint with heat-shrink and put the D1 mini in a small box. Add strain relief so pulling a cable does not pull a solder joint.
10. **Check before power:** with the multimeter in continuity mode, make sure **+** and **GND** are not shorted, at the supply plug and at the board's 5V and G pins.

Rules that prevent damage:

- **Never connect 12 V to the D1 mini** (not to 5V, not to any pin).
- **Do not power the board from USB and the supply at the same time** unless your board has a diode on its 5V pin. Unplug the supply while the board is on USB for flashing; the ground can stay connected.
- **Do not hold the button while plugging in.** D3 held to ground at power-up puts the ESP8266 into flashing mode; just power it up again without pressing.
- **Long strings:** if the far end turns yellowish or reddish on white, feed power into the string again in the middle or at the end ("power injection"): connect **+** and **GND** of the same supply there, with its own fuse. Never connect **+** of two different supplies together; connect only their grounds.

## Power: how big a supply

A single WS2812B LED at full white draws up to about 60 mA at 5 V. A 12 V WS2811 pixel draws less current, often 15–20 mA. Check your string's specification.

| LEDs | 5 V, full white | 5 V, typical effects (about 30 %) |
| --- | --- | --- |
| 100 | 6 A | 2 A |
| 200 | 12 A | 4 A |
| 300 | 18 A | 6 A |
| 395 | 24 A | 8 A |
| 500 | 30 A | 10 A |

Most effects light only part of the string, and rarely full white, so a supply for about a third of the maximum works in practice **if you keep brightness moderate**. Example: 300 LEDs at 5 V → a 5 V 10 A supply. Bigger supplies are fine; the LEDs take only what they need.

- The firmware does not limit current. Keep the brightness slider lower if the supply is small: an overloaded supply cuts out or the LEDs flicker.
- Choose the fuse **above** the normal current and **below** what the thinnest wire and connector are rated for.
- Use thicker wire for higher current: 0.75 mm² for up to about 6 A, 1.5 mm² for up to about 10 A over short runs.
- Indoors, use an adapter meant for indoor use. Do not open or wire mains (230 V / 120 V) yourself unless you are qualified; use a closed adapter with a DC plug.

## First test

1. Before connecting the whole string, test with the first 10–20 LEDs if you can, or set the brightness low.
2. Power up. A new garland starts **switched off** and opens the `LumaFir Setup` Wi‑Fi. Set it up and pair as in the [install guide, step 3](../INSTALL.md#3-connect-the-garland-to-wi-fi).
3. Switch it on, choose **Solid**, and check red, green and blue one by one. Then play **Rainbow**.
4. Feel the supply, wires and connectors after 10 minutes at your usual brightness: they may be warm, not hot.

## Troubleshooting

| What you see | Likely cause | What to do |
| --- | --- | --- |
| Nothing lights at all | Data wire on the wrong end of the string, or on the wrong pin | Move data to **DIN** at the input end; check it is on **D1**. |
| Nothing lights, the garland is on in the app | No common ground | Connect board **G** to supply **−**. |
| First LED wrong colour, rest dark or random | First pixel damaged, or no resistor and a long data wire | Cut off the first pixel or shorten the data wire, keep the resistor near the board. |
| Red and green swapped | Colour order | Flash the firmware file with the other order (GRB ↔ RGB). |
| Flicker, random colours | Missing ground, long data wire, weak supply | Check ground; shorten data; lower brightness or use a bigger supply. |
| End of the string yellow/red on white | Voltage drop | Add power injection at the end (same supply, own fuse). |
| Only part of the string lights | Firmware built for fewer LEDs | Flash the file with the next larger LED count. |
| Board restarts when the LEDs get bright | Supply overloaded | Lower brightness, bigger supply, thicker power wires. |
| Computer does not see the board | Charge-only USB cable or missing driver | Use a data cable; install the CH340 driver. |
| `LumaFir Setup` does not appear | Board not flashed, or it already has Wi‑Fi | Flash again with Erase Flash; or find the garland on your home Wi‑Fi. |

## Other boards

A NodeMCU ESP8266 board has the same D1 (GPIO5) and D3 (GPIO0) pins and can be wired the same way; it is not tested yet. ESP32 boards are not supported yet.

## Credits

The wiring concept comes from [AlexGyver's GyverTwink](https://github.com/AlexGyver/GyverTwink) and its [original drawings](https://github.com/AlexGyver/GyverTwink/tree/main/schemes). See the [third-party notices](../../THIRD_PARTY_NOTICES.md).
