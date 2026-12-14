# LumaFir

<img src="assets/branding/LumaFir_logo_black_outline.png" alt="LumaFir" width="144">

**LumaFir — Open-Source 2D/3D LED Christmas Tree Controller**

[Русский](README_RU.md)

LumaFir renders addressable LED effects on an ESP8266 and lets you control the tree from an Android app and from Home Assistant. The reference build uses a D1 mini and 395 LEDs on a camera-calibrated tree.

## Quick start

1. **Build:** a Wemos D1 mini, an addressable LED string and a power supply. [Assembly and wiring guide with diagrams](docs/hardware/README.md).
2. **Flash** the ready firmware from the browser, no compiling: [install guide, step 2](docs/INSTALL.md#2-flash-the-firmware).
3. **Connect** to Wi‑Fi with the phone app or any browser. The garland pairs with the app and Home Assistant by itself, no passwords or tokens to type: [step 3](docs/INSTALL.md#3-connect-the-garland-to-wi-fi).
4. **Control** it from the [Android app](docs/INSTALL.md#4-install-the-phone-app) and [Home Assistant](docs/INSTALL.md#5-add-the-garland-to-home-assistant), then [check that everything works](docs/INSTALL.md#6-check-that-everything-works).

## Download

Latest version **v0.7.0-beta.1** ([all releases](https://github.com/Egorka555/LumaFir/releases)):

| | Download |
| --- | --- |
| Firmware (D1 mini) | [Release page](https://github.com/Egorka555/LumaFir/releases/tag/v0.7.0-beta.1): pick `LumaFir-0.7.0-<LEDs>-<order>.bin` ([which one?](docs/INSTALL.md#which-firmware-file)) |
| Android app | [LumaFir-0.6.0.apk](https://github.com/Egorka555/LumaFir/releases/download/v0.7.0-beta.1/LumaFir-0.6.0.apk) |
| Home Assistant | [LumaFir-HomeAssistant-0.9.0.zip](https://github.com/Egorka555/LumaFir/releases/download/v0.7.0-beta.1/LumaFir-HomeAssistant-0.9.0.zip) or HACS custom repository |

## Real Hardware Demonstration

[![Rings on the 395-LED tree](assets/effects/rings.jpg)](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rings.mp4)

[Watch the original Rings MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rings.mp4) · [All nine effects](#effects)

LumaFir is an independent open-source development based on AlexGyver’s GyverTwink project. The underlying concept, original hardware design and wiring references, and foundational firmware derive from GyverTwink. LumaFir extends this foundation with custom LED effects and Home Assistant functionality, building on additional open-source work. See [Credits & Licenses](#credits--licenses) for original authors and components.

- [Quick start](#quick-start) · [Download](#download)
- [Features](#features)
- [Hardware and firmware](#hardware-and-firmware)
- [Home Assistant and calibration](#home-assistant-and-calibration)
- [Effects](#effects)
- [Updates and FAQ](#updates-and-faq)
- [Support LumaFir](#support-lumafir)
- [Credits & Licenses](#credits--licenses)

## Features

- On-device effects with 2D and 3D LED maps, palettes, previews and ten presets per effect on the verified persistent profile.
- Four playlists and a weekly schedule. The controller can continue playback independently of Home Assistant.
- Android app: remote, effects with live preview, playlists, schedule, presets, palettes, camera calibration and new garland setup.
- Wi‑Fi setup and automatic pairing after flashing: no credentials in the firmware.
- LumaFir panel and calibration UI in English, Lithuanian and Russian. The existing HA domain, entity identifiers and API remain compatible.

## Hardware and firmware

Start with the [parts list, wiring diagrams and power table](docs/hardware/README.md). The controller is a 4 MiB D1 mini with LED data on D1 (GPIO5) and an optional button on D3 (GPIO0), the same wiring as GyverTwink. 5 V and 12 V strings are covered.

Ready firmware files for 50–500 LEDs in GRB and RGB order are on the release page; [flash one from the browser](docs/INSTALL.md#2-flash-the-firmware). Other configurations can be [built from source](docs/INSTALL.md#build-from-source).

## Home Assistant and calibration

[Install the integration manually or through HACS Custom Repositories](docs/INSTALL.md#5-add-the-garland-to-home-assistant) and [capture a 2D or 3D map](docs/INSTALL.md#7-calibrate-the-2d3d-map). Core 2026.11.2 is the tested version. Changes to the tree or LED order require a fresh map for accurate spatial effects.

## Effects

Recordings from the physical tree. MP4 and GIF links open the release assets and may prompt a download. The release assets keep the original videos and supplied GIF files byte-for-byte.

| Effect | Original | Preview |
| --- | --- | --- |
| Rings | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rings.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rings.gif) |
| Fill | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Fill.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Fill.gif) |
| Snowfall | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Snowfall.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Snowfall.gif) |
| Fire | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Fire.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Fire_Effect.gif) |
| Twinkle | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Twinkle.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Twinkle.gif) |
| Noise | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Noise.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Noise.gif) |
| Diagonal Gradient | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Diagonal_Gradient.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Diagonal_Gradient.gif) |
| Depth Wave | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Depth_Wave.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Depth_Wave.gif) |
| Rainbow | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rainbow.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rainbow.gif) |

Solid is also available for steady light and color-order checks.

## Updates and FAQ

- **How do I cycle effects?** In Playlists, add each effect or preset to a playlist, set its duration, save it and activate it from Control.
- **Why is my spatial effect missing?** Install a suitable map and confirm that the device reports it. The panel filters unavailable effects.
- **Why do red and green swap?** The colour order of your string differs. Flash the firmware file with the other order (GRB ↔ RGB); settings are kept.
- **Is there an iPhone app?** Not yet. Use Home Assistant on the iPhone.
- **How do I update?** Read the [update instructions](docs/INSTALL.md#8-updates-and-recovery). Use the same verified hardware profile and keep a private backup. See the [changelog](CHANGELOG.md) for tested behavior and the [security policy](SECURITY.md) for reporting.

## Support LumaFir

If you enjoy LumaFir, you’re welcome to buy the developer a coffee or support ongoing work through [Revolut](https://revolut.me/petrovskij), or with the **Sponsor** button at the top of this page. Support is entirely optional and the project is free to use.

Scan to send money through Revolut, even without a Revolut account:

<img src="docs/images/revolut-qr.png" alt="Revolut QR code for @petrovskij" width="220">

## Credits & Licenses

[AlexGyver’s GyverTwink](https://github.com/AlexGyver/GyverTwink) provided the concept, original firmware and wiring references. [greed54’s HA integration and extended firmware](https://github.com/Greed54/ha-gyver-twink) informed the Home Assistant panel and control approach. [AlexGyver’s FireFX](https://github.com/AlexGyver/FireFX) provided ideas for the spatial fire renderer. See the [MIT license](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md) for attribution and asset terms.
