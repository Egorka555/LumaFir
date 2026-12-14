# Install LumaFir

This guide takes you from a soldered controller to a garland you control from your phone and from Home Assistant. You do not need to compile anything or type any passwords or tokens into files.

1. [Build the hardware](#1-build-the-hardware)
2. [Flash the firmware](#2-flash-the-firmware)
3. [Connect the garland to Wi‑Fi](#3-connect-the-garland-to-wi-fi)
4. [Install the phone app](#4-install-the-phone-app)
5. [Add the garland to Home Assistant](#5-add-the-garland-to-home-assistant)
6. [Check that everything works](#6-check-that-everything-works)
7. [Calibrate the 2D/3D map](#7-calibrate-the-2d3d-map)
8. [Updates and recovery](#8-updates-and-recovery)

## Downloads

All files are on the [Releases page](https://github.com/Egorka555/LumaFir/releases). The current version is **v0.7.0-beta.1**:

| What | File |
| --- | --- |
| Firmware for the D1 mini | `LumaFir-0.7.0-<LEDs>-<order>.bin`, see [which file to pick](#which-firmware-file) |
| Android phone app | [LumaFir-0.6.0.apk](https://github.com/Egorka555/LumaFir/releases/download/v0.7.0-beta.1/LumaFir-0.6.0.apk) |
| Home Assistant integration | [LumaFir-HomeAssistant-0.9.0.zip](https://github.com/Egorka555/LumaFir/releases/download/v0.7.0-beta.1/LumaFir-HomeAssistant-0.9.0.zip), or through HACS |

> **Beta.** Firmware 0.7.0 is the first public build with Wi‑Fi setup and pairing after flashing. Its building blocks are covered by automated tests, but this exact build has not yet been run on a real garland. Please [report problems](https://github.com/Egorka555/LumaFir/issues).

## 1. Build the hardware

Follow the [assembly and wiring guide](hardware/README.md). In short: a Wemos D1 mini, an addressable LED string (WS2812B or WS2811), a power supply sized for the string, LED data on pin **D1**, optional button from **D3** to **G**.

## 2. Flash the firmware

### Which firmware file

Each firmware file is built for a number of LEDs and a colour order:

- **LEDs:** 50, 100, 200, 300, 395, 400 or 500. Pick your exact count, or the next larger one. Extra addresses are simply unused. A smaller number leaves the end of the string dark.
- **Colour order:** `GRB` for most WS2812B strings, `RGB` for many WS2811 strings. If you do not know, take `GRB`. If red and green come out swapped in step 6, flash the other file. Your Wi‑Fi and tokens survive that.

Example: 300 WS2812B LEDs → `LumaFir-0.7.0-300-GRB.bin`. Each `.bin` has a `.sha256` file with its checksum.

Firmware for other LED counts, other pins or ESP boards is built from source: see [Build from source](#build-from-source).

### Flash from the browser (Chrome or Edge on a computer)

1. Download the `.bin` file for your garland.
2. Unplug the LED power supply. Connect the D1 mini to the computer with a **data** USB cable. If the computer does not see a new port, install the [CH340 driver](https://www.wch-ic.com/downloads/CH341SER_ZIP.html) (most D1 mini clones use this chip).
3. Open [Espressif ESP Tool](https://espressif.github.io/esptool-js/) in Chrome or Edge. Set **Baudrate** to 460800 and press **Connect**. Choose the USB serial port in the browser's list.
4. For a **new** controller, or one that ran other firmware before, press **Erase Flash** and wait for it to finish. Skip this when updating LumaFir 0.7.0 or newer: erasing removes the Wi‑Fi settings, tokens, map, playlists and presets.
5. Under **Program**, set **Flash Address** to `0x0`, choose the `.bin` file and press **Program**. When the log says the flash is complete, unplug USB and plug it back in.

### Flash from the command line

With Python installed:

```sh
python -m pip install esptool
python -m esptool --chip esp8266 erase-flash          # new controller only
python -m esptool --chip esp8266 write-flash 0x0 LumaFir-0.7.0-300-GRB.bin
```

esptool finds the port by itself. Add `--port COM5` (Windows) or `--port /dev/ttyUSB0` (Linux) if there are several.

## 3. Connect the garland to Wi‑Fi

A freshly flashed garland has no Wi‑Fi settings. A few seconds after power-up it opens its own Wi‑Fi network called **LumaFir Setup** and keeps it open until it is set up. The garland needs a **2.4 GHz** network.

**With the Android app (recommended):** install the app (step 4) and tap **Set up a new garland**. The app joins `LumaFir Setup`, shows the networks the garland can see, sends your Wi‑Fi name and password, comes back to your home network, finds the garland and pairs with it. Nothing to type except the Wi‑Fi password.

**With any phone or computer browser:** join the `LumaFir Setup` network (no password), open `http://192.168.4.1/setup`, pick your network, enter its password and save. The garland joins your Wi‑Fi and closes `LumaFir Setup`. Find its new address in your router's list of connected devices (it is called `lumafir`). For the next 10 minutes the garland accepts pairing, so you can add it to Home Assistant (step 5) right away without any tokens.

If the garland ever loses your Wi‑Fi (new router, new password), it opens `LumaFir Setup` again after a minute, for 5 minutes at a time, until it is set up again.

### What pairing is

The garland protects its controls with two random passwords (tokens) that it creates for itself the first time it starts. Pairing hands those tokens to your phone or Home Assistant, so you never see or type them. The garland only gives them out while pairing is open:

- for 10 minutes after the first Wi‑Fi setup;
- for 5 minutes after you **hold the button 5 seconds** (if you fitted the button);
- for 5 minutes after **Device → Open pairing for 5 minutes** in a phone that is already paired.

## 4. Install the phone app

The app works on Android 8 or newer and controls the garland directly over Wi‑Fi, without Home Assistant. Languages: English, Lithuanian and Russian.

1. On the phone, download [LumaFir-0.6.0.apk](https://github.com/Egorka555/LumaFir/releases/download/v0.7.0-beta.1/LumaFir-0.6.0.apk) and open it.
2. Android asks to allow installing apps from this source (the browser or file manager). Allow it and install. The app is not in Google Play; that is why Android asks.
3. Open LumaFir. On the phone's home Wi‑Fi it finds garlands by itself:
   - a **new** garland: tap **Set up a new garland** (step 3);
   - an **already set up** garland: tap it, then **Pair**. If pairing is closed, hold the garland's button 5 seconds, or open pairing from a paired phone, and tap **Pair** again.

There is no iPhone app yet. On an iPhone, use Home Assistant.

## 5. Add the garland to Home Assistant

Tested with Home Assistant 2026.11.2.

### Install the integration

**HACS:** open HACS → ⋮ → **Custom repositories**, add `https://github.com/Egorka555/LumaFir` with type **Integration**. Find **LumaFir**, open it, press **Download** (turn on **Show beta versions** to see v0.7.0-beta.1). Restart Home Assistant.

**Manually:** download [LumaFir-HomeAssistant-0.9.0.zip](https://github.com/Egorka555/LumaFir/releases/download/v0.7.0-beta.1/LumaFir-HomeAssistant-0.9.0.zip) and unzip it into the `custom_components` folder in your Home Assistant configuration folder, so that you get `config/custom_components/gyvertwink_custom/manifest.json`. Restart Home Assistant. (The folder keeps its old name for compatibility.)

### Add the garland

1. Make sure pairing is open (see [What pairing is](#what-pairing-is)): within 10 minutes of the Wi‑Fi setup, or after holding the button 5 seconds, or after **Open pairing** in the phone app.
2. Settings → Devices & services → **Add integration** → **LumaFir**.
3. Enter the garland's address (for example `192.168.1.72`; the phone app shows it under Device), keep port `80`, **leave both token fields empty** and submit. Home Assistant receives the tokens from the garland.

If you built the firmware yourself with tokens in `local_config.h`, type those tokens into the two fields instead.

### Add the LumaFir panel

The integration adds a light entity. The full panel (effects, playlists, schedule, calibration) is a dashboard card:

1. Settings → Dashboards → ⋮ → **Resources** (turn on Advanced mode in your user profile if you do not see it) → **Add resource**: URL `/gyvertwink-custom/calibration/studio.mjs?v=0.8.1`, type **JavaScript module**.
2. Create a dashboard called LumaFir, open it, ⋮ → **Edit dashboard** → **Raw configuration editor**, and paste [`ui/studio-card.yaml`](../ui/studio-card.yaml). Change `entity` to your LumaFir light entity, for example `light.lumafir`.
3. Reload the page (Ctrl+F5) after each integration update. Keep only one LumaFir resource.

## 6. Check that everything works

Do these checks at low brightness first.

1. **Power and data:** a new garland starts switched off. Switch it on in the app or Home Assistant: the LEDs light up. If nothing lights, check the [troubleshooting table](hardware/README.md#troubleshooting).
2. **Colours:** in the app or Home Assistant choose **Solid** and set red, then green, then blue. If red shows as green (or the other way round), flash the file with the other colour order.
3. **Length:** in Solid, the whole string should light. If the end stays dark, pick a firmware with more LEDs.
4. **Effects:** play **Rainbow** and **Twinkle**. Even, smooth colours mean the data and power wiring are good. Flicker or random colours point to ground or data wiring.
5. **Button (if fitted):** one click → next effect; double click → on/off; hold 5 seconds → pairing opens (the app's Device tab shows it).
6. **Phone app:** on/off, brightness and effects respond within a second; the Device tab shows firmware 0.7.0.
7. **Home Assistant:** the LumaFir light entity changes when you switch the garland from the phone (within about 5 seconds), and the other way round.
8. **Restart:** unplug the garland for 10 seconds. It returns to your Wi‑Fi with the same effect and settings.

## 7. Calibrate the 2D/3D map

Spatial effects (Rings, Fill, Snowfall, Fire, Depth Wave, Spiral and others) need to know where each LED is. Hang the string on the tree first; any change of the LEDs afterwards needs a new map.

**Phone app:** Device → **Camera calibration**. Put the phone on something steady, dim the room, and follow the screen: one front view gives a 2D map, three views (left, front, right) a 3D map. Save the map to the garland.

**Home Assistant:** the panel's **Calibrate** tab does the same with a camera of the device you open Home Assistant on. It needs the technical token (paired automatically, or typed in) and a secure (HTTPS) Home Assistant address so the browser allows the camera.

After saving, the Device tab or Settings shows the map size. Download a backup of the map from the panel.

## 8. Updates and recovery

- **Firmware update:** flash the new `.bin` as in step 2 **without** Erase Flash. Settings, map, playlists, tokens and Wi‑Fi are kept. Make a backup in the panel first.
- **App update:** install the new APK over the old one. Paired garlands are kept.
- **Home Assistant update:** HACS → LumaFir → Update, or replace the folder; restart, then reload the browser.
- **Moved to a new router:** the garland opens `LumaFir Setup` after a minute; set it up again as in step 3.
- **Lost phone / reset pairing:** hold the button 5 seconds and pair again. To make new tokens, erase the flash and set the garland up from scratch (you lose the map unless you have its backup).

### Build from source

For other LED counts, pins, LED chips or boards, build with PlatformIO:

```sh
python -m venv .venv
.venv/bin/python -m pip install platformio==6.1.18     # Windows: .venv\Scripts\python
cd firmware
PLATFORMIO_BUILD_FLAGS="-DGT_LED_COUNT=250 -DGT_LED_ORDER=RGB" pio run -e esp8266_release
```

The image is `firmware/.pio/build/esp8266_release/firmware.bin`. [`release_config.h`](../firmware/include/release_config.h) lists the settings. For a fully private profile with the Wi‑Fi and tokens built in, copy `firmware/include/local_config.example.h` to `local_config.h` (ignored by Git) and build `esp8266_stock_timing`. Over-the-air updates with [`tools/ota_upload.py`](../tools/ota_upload.py) are supported for the verified profile (395 LEDs, GPIO5, RGB) and need the technical token.

### Flash layout

The firmware stores its data in raw sectors of the 4 MiB flash: settings journals at `0x300000`, `0x302000`, `0x306000`, `0x328000` and `0x32A000`, the map at `0x304000`, preset banks from `0x308000` (stride `0x2000`), V5/V6 settings and presets at `0x32C000`–`0x335FFF`, and the paired tokens at `0x336000`. Do not put a file system over these addresses.
