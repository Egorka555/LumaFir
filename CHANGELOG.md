# Changelog

## Release v0.7.0-beta.1

- Ready firmware files for 50–500 LEDs in GRB and RGB order, the signed Android app and the Home Assistant integration as release downloads. New [install guide](docs/INSTALL.md) (flash from the browser, Wi‑Fi setup, phone, Home Assistant, checks) and [assembly guide](docs/hardware/README.md) with drawn 5 V and 12 V wiring diagrams. All documentation is in English, with a Russian README.

## Firmware 0.7.0

- Public release profile `esp8266_release` without Wi‑Fi or tokens inside. A new controller opens `LumaFir Setup` a few seconds after power-up and keeps it open until it is set up. On first start the controller makes its own random API and technical tokens and keeps them in flash at `0x336000`. Builds with tokens in `local_config.h` keep using those.
- Pairing hands the tokens to the phone app or Home Assistant: through the setup portal during first setup (`GET /setup/pair` with the portal nonce), or over the home network with `POST /api/v1/pair` while the pairing window is open: 10 minutes after first setup, 5 minutes after holding the button 5 seconds, or after a paired client opens it with `POST /api/v1/pairing`.
- The release profile has no output limit (`GT_LED_MAX_LEVEL 255`), as on the reference tree.
- Covered by host tests; **not yet run on a real controller.**

## Phone app 0.6.0

- New garland setup pairs the app automatically. The connect screen has **Pair** for a garland with an open pairing window, and the Device tab has **Open pairing for 5 minutes** for Home Assistant or another phone.

## Home Assistant integration 0.9.0

- Leave the token fields empty to pair with a controller running firmware 0.7.0 or newer. A closed pairing window shows how to open it. Typed tokens work as before.

## Firmware 0.6.2

- The temporary setup network is now called `LumaFir Setup` (was `GyverTwink Setup`). The example hostname is `lumafir`. The phone app 0.5.0 joins `LumaFir Setup`, so a controller needs firmware 0.6.2 for setup from the phone.

## Phone app 0.5.0 (stage 5)

- New garland setup through the controller's `LumaFir Setup` access point: the phone joins it, lists the networks the controller sees, sends the home Wi‑Fi name and password with the portal's one-time nonce, returns to the home network and finds the new controller there. Not yet verified with a controller in setup mode.
- The launcher icon is now the Home Assistant brand icon.

## Phone app 0.4.0 (stage 4)

- Camera calibration on the phone: scan a 2D view or three 3D views with the back camera while the controller lights LEDs one by one, build the 3D map on the phone with a TypeScript port of the Home Assistant solver, send the 2D or 3D map to the controller, and restore the map the controller had before. The solver passes the same synthetic three-view test as `tests/calibration.py` and builds a 395-LED map in about 0.2 s in the browser. Not yet verified with a real scan or on the controller.

## Phone app 0.3.0 (stage 3)

- Favourites, palettes and effect presets. A star on each effect marks a favourite. A palettes sheet creates, edits and deletes the four custom palettes. The effect settings sheet loads, saves, renames and deletes the effect's ten presets, and a change made meanwhile from another device is refused, not overwritten. Verified against the controller: a favourite, a palette and a preset were created, changed and removed, and the library, the snowfall presets, playlists and schedule matched the backup byte for byte.

## Phone app 0.2.0 (stage 2)

- Playlists tab: edit the four playlists (duration, transition, shuffle, favourites-only, up to 12 steps with effect, own duration, favourite, skip and order), start a playlist, and edit the weekly schedule (enable, POSIX time zone suggested from the phone, up to 14 on/off events by time and weekday). Edits stay on the phone until saved and are checked against the firmware's limits first. Verified against the controller: playlist and schedule changes were saved, read back and restored, and the controller data matched the backup byte for byte.

## Phone app 0.1.0 (stage 1)

- New Android app in `mobile/` (Capacitor + TypeScript) for direct control of a LumaFir controller over Wi‑Fi in Russian, Lithuanian and English: subnet discovery or manual address, app and technical tokens kept in Android secure storage, power, brightness, playlist transport, effect catalog and effect settings with a 30-second preview, then keep or cancel. Advanced effect options and translations are shared with Studio. Verified from a PC against the controller with firmware 0.6.1. See [mobile/README.md](mobile/README.md).

## Firmware 0.6.1

- Program the optional physical button from the AlexGyver wiring (D3 / GPIO0 to GND), enabled with `GT_BUTTON_PIN` in `local_config.h`. A single click selects the next effect the controller can render, or the next cue when a playlist is active. A double click switches the garland on or off. The input is debounced (30 ms), single and double clicks are separated by a 350 ms window, and long presses (800 ms or more) and triple clicks are ignored. The button is inactive during OTA and calibration. Home Assistant shows the change on its next 5-second poll.

## Firmware 0.5.14 and Home Assistant 0.7.1

- Audited Spiral against Issue #4. Added spacing, crossing priority/blending, manual color contrast, trail brightness and pause-on-fireworks controls. Fixed whole-helix rotation, zero rotation speed, paint ribbon width and palette use for rainbow spirals.
- Open all applicable editor groups and fix conditional controls. Show cycle durations in seconds. Translate every effect in native HA attributes in RU/EN/LT.
- Migrate installed V4 settings and Spiral preset banks to separate reserved sectors with backward-compatible readers. See [the audit](docs/SPIRAL_AUDIT.md).
- Crossing priority applies only where both moving segments are present, preserving the opposite stream elsewhere.
- Keep chosen ribbon colors in running, whole and opposing modes. Automatic pair changes apply to continuous repainting.

## Home Assistant deployment on 2026-11-29

- Updated the live integration and Studio resource from 0.6.1 to 0.7.0 after backing up the integration and configuration. Home Assistant configuration validation passed and Core was restarted.
- Confirmed `3D Spiral` in the light entity's effect list and opened the Russian `3D-Спираль` editor in Studio. All five parameter groups and the preview/preset controls are present. Added the missing effect description in Russian, English and Lithuanian.

## Firmware 0.5.11

- Suspend rendering and playback advancement while an OTA session is active. Authenticated bulk API reads return `409 ota_active` until the session ends, keeping catalog and export allocations out of the OTA memory budget. State, capabilities and OTA status remain accessible.
- Hardware verification on 2026-11-29 installed the private build over USB, then transferred the complete 402,576-byte image over Wi-Fi in 256-byte blocks, validated SHA-256, explicitly committed and confirmed 0.5.11 after reboot. Heap remained around 6,344 bytes during transfer. The bulk-read guard returned the expected error.
- After the OTA reboot, the full 395-LED 3D map, playlists, schedule, library and all ten existing effect preset banks matched the original pre-0.5.7 private export. The catalog returned all eleven effects including Spiral. Both original tokens still authenticated. Firmware, host regressions, HA checks and secret scan passed CI for the code revision.

## Firmware 0.5.10

- Expose free heap and largest free block in capabilities and OTA status for hardware diagnostics. The controller reported 12,216 bytes free before OTA begin and 7,648 afterwards. A 256-byte transfer passed both image headers and reached 8,192 bytes with verified offsets before explicit cancellation.

## Firmware 0.5.9

- Reduce OTA blocks to 256 bytes to lower HTTP parsing and staging memory use on the 395-LED ESP8266. The uploader accepts both the new 256-byte protocol and the previous 1,024-byte protocol.
- USB verification on 2026-11-29 installed 0.5.8 and confirmed that the complete 3D map, playlists, schedule, library and all existing preset banks matched the private pre-update backup. A full 4 MiB Flash backup was saved before USB installation.
- A subsequent OTA check reproduced a disconnect at offset 1,024 with 0.5.8. The 0.5.9 private build uses 61,772 bytes of static RAM and retains the existing tokens and hardware profile.

## Firmware 0.5.8

- Release legacy journal migration buffers before starting Wi-Fi. On the 395-LED ESP8266, this frees RAM needed to serve the effects catalog and export the 3D map.
- Private build uses 62,540 bytes of static RAM, down from 68,684 in 0.5.7. Image size is 400,544 bytes.
- Hardware verification on 2026-11-29 installed 0.5.7 over OTA and confirmed the version and retained playlists, schedule, library and all ten existing effect preset banks. The effects endpoint then timed out and map export returned incomplete data. A complete 395-LED 3D export remains in the private pre-update backup.
- Installation of 0.5.8 is pending. The running 0.5.7 accepted OTA begin but rejected or disconnected on the first 1,024-byte block. Incomplete sessions were cancelled. USB recovery requires access to the controller's serial port. Runtime verification of the memory fix remains pending.

## Firmware 0.5.7

- Assigned a distinct firmware version to the 3D Spiral build so controllers running 0.5.6 can update over OTA.
- PlatformIO selects `local_config.h` on the stock ESP8266 toolchain, which lacks `__has_include`.
- The uploader checks the image against both controller tokens before starting OTA and reports the controller's API error code alongside the HTTP status.
- CI labels the public firmware artifact as an example build and includes its SHA-256 file.

## v0.5.6-beta.1

First public beta snapshot with firmware **0.5.6** and Home Assistant integration **0.6.1**.

- Spatial Fire with zero to ten independently rising sparks, with a default maximum of four. Existing presets and previews keep working.
- Snowfall deposits one local LED per successful landing. Options include full accumulation and continuous snowfall with accumulation in the lower third.
- Rings, Fill, Snowfall and Fire use calibrated LED geometry. The other effects include Solid, Rainbow, Twinkle, Noise, Diagonal Gradient and Depth Wave.
- LumaFir Home Assistant panel with English, Lithuanian and Russian. Preserved API, integration domain, identifiers, settings, maps and presets.
- Documented first-time installation, calibration and OTA on the validated hardware profile.

Earlier hardware verification of the same firmware on the reference 395-LED build measured a median 33 ms frame interval at maximum spark count. The example-profile binary in this beta is built with networking and rendering disabled until a private profile is compiled.

## Previous firmware milestones

- **0.5.4** added validated OTA and USB recovery instructions for the reference profile.
- **0.5.3** added spatial Fire.
- **0.5.2** fixed local Snowfall accumulation.
- **0.5.1** introduced ten preset slots per effect.
- **0.5.0** added Rings, Fill and Snowfall and migrated the favorites mask and settings journal.
