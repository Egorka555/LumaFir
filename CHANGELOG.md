# Changelog

## Firmware 0.5.8

- Release legacy journal migration buffers before starting Wi-Fi. On the 395-LED ESP8266, this frees RAM needed to serve the effects catalog and export the 3D map.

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
