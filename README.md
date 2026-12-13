# LumaFir

This development branch adds rebuilt Snake and 3D Spiral effects. Both have software regression coverage; physical acceptance of this implementation is pending. See the [implementation report](docs/MOVING_EFFECTS.md).

<img src="assets/branding/LumaFir_logo_black_outline.png" alt="LumaFir" width="144">

**LumaFir — Open-Source 2D/3D LED Christmas Tree Controller**

[Русский](README_RU.md)

LumaFir renders addressable LED effects locally on an ESP8266 and lets you manage the tree from Home Assistant. The reference build uses a D1 mini and 395 pixels on a calibrated tree.

## Real Hardware Demonstration

[![Rings on the 395-LED tree](assets/effects/rings.jpg)](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rings.mp4)

[Watch the original Rings MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rings.mp4) · [All nine effects](#effects)

LumaFir is an independent open-source development based on AlexGyver’s GyverTwink project. The underlying concept, original hardware design and wiring references, and foundational firmware derive from GyverTwink. LumaFir extends this foundation with custom LED effects and Home Assistant functionality, building on additional open-source work. See [Credits & Licenses](#credits--licenses) for original authors and components.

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
- LumaFir panel and calibration UI in English, Lithuanian and Russian. The existing HA domain, entity identifiers and API remain compatible.

## Hardware and firmware

Start with the [BOM, diagrams and power calculations](docs/hardware/README.md). The validated profile is a 4 MiB D1 mini with data on GPIO5 (D1). Strip voltage and color order depend on the hardware. A NodeMCU can share the signal wiring, with board and Flash validation still required. ESP32-WROOM-32U is a future target.

Follow the [first-flash guide](docs/INSTALL.md#first-flash) to configure PlatformIO and provision the controller privately. The beta binary is an offline reference build with the example profile. Build with a private local profile to operate the tree.

## Home Assistant and calibration

[Install the integration manually or through HACS Custom Repositories](docs/INSTALL.md#home-assistant) and [capture a 2D or 3D map](docs/INSTALL.md#calibration). Core 2026.11.2 is the tested version. Changes to the tree or LED order require a fresh map for accurate spatial effects.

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
- **Why do red and green swap?** Check the actual strip with individual primary colors and correct `GT_LED_ORDER` in your private build profile.
- **How do I update?** Read the [USB and OTA instructions](docs/INSTALL.md#updates-and-recovery). Use the same verified hardware profile and keep a private backup. See the [changelog](CHANGELOG.md) for tested behavior and the [security policy](SECURITY.md) for reporting.

## Support LumaFir

If you enjoy LumaFir, you’re welcome to buy the developer a coffee or support ongoing work through [Revolut](https://revolut.me/petrovskij), or with the **Sponsor** button at the top of this page. Support is entirely optional and the project is free to use.

Scan to send money through Revolut, even without a Revolut account:

<img src="docs/images/revolut-qr.png" alt="Revolut QR code for @petrovskij" width="220">

## Credits & Licenses

[AlexGyver’s GyverTwink](https://github.com/AlexGyver/GyverTwink) provided the concept, original firmware and wiring references. [greed54’s HA integration and extended firmware](https://github.com/Greed54/ha-gyver-twink) informed the Home Assistant panel and control approach. [AlexGyver’s FireFX](https://github.com/AlexGyver/FireFX) provided ideas for the spatial fire renderer. See the [MIT license](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md) for attribution and asset terms.
