# LumaFir phone app

Android app (Capacitor + TypeScript) that controls a LumaFir controller directly
over the home Wi‑Fi, without Home Assistant. Interface languages: Russian,
Lithuanian, English.

## Stage 1 (this version)

- Finds controllers on the phone's Wi‑Fi subnet. The firmware has no mDNS, so
  the app probes each address; a LumaFir controller answers an
  unauthenticated request with `401 {"error":"unauthorized"}`. An address can
  also be entered manually.
- Asks for the app token (`GT_API_TOKEN`) and, optionally, the technical token
  (`GT_CALIBRATION_TOKEN`). Both are checked against the controller and stored
  in Android secure storage (Keystore). The tokens are compiled into the
  firmware, so the app cannot change them on the device.
- Remote: power, brightness, active playlist (previous / pause / next),
  favourite effects.
- Effects: catalog by category, effects that need a map are locked, effect
  settings with a 30-second preview on the tree (`POST /api/v1/preview`), then
  keep (`PUT`) or cancel (`DELETE`), exactly as in Studio. Advanced options are
  rendered by Studio's own `advanced-options.mjs`.
- Device: firmware, LED count, map, calibration availability, name, tokens,
  language.

## Stage 2

- Playlists tab: the four playlists with default duration, transition,
  shuffle and favourites-only; up to 12 steps each with effect, own duration,
  favourite and skip, reordering, add and remove; start a playlist. Saving
  replaces all playlists at once (`PUT /api/v1/playlists`) and the controller
  restarts the playing playlist from its first step.
- Weekly schedule: enable, POSIX time zone (suggested from the phone's zone),
  up to 14 on/off events with time and days (`PUT /api/v1/schedule`).
- Edits stay local until saved. The app checks the firmware's limits first:
  durations, at most 12 steps, the playing playlist keeps a playable step,
  every event has a day, no two events at the same time on the same day.

## Stage 3

- Favourites: a star on every effect in the Effects tab. Favourite effects
  are the quick buttons on the remote screen.
- Palettes: the four built-in palettes and four custom slots. Create, edit
  (2 to 8 colours spread evenly, optional hard edges) and delete a custom
  palette. Custom palettes can be picked in effect settings.
- Effect presets: the effect settings sheet lists the effect's ten preset
  slots. Load one into the editor, save the current settings under a name,
  rename or delete. Each change sends the slot as last read, so a change made
  meanwhile from Studio is refused (`409 preset_changed`) instead of lost.
- Favourites and palettes are saved with `PUT /api/v1/effects-library`
  (the whole library at once), presets with `PUT /api/v1/effect-presets`.

## Stage 4

- Camera calibration (Device tab, needs the technical token). Same method as
  the Studio calibration card: the controller lights one LED at a time
  (`POST/PUT/DELETE /api/v1/calibration`), the phone's back camera finds it
  (Studio `vision.mjs`), and the captured view is kept on the phone.
- A 2D map from one front view, or a 3D map from left, front and right views.
  The 3D solver is a TypeScript port of the Home Assistant NumPy solver
  (`src/linalg.ts`, `src/solver.ts`), with the same thresholds, data formats
  and map packing, checked on the same synthetic scene as
  `tests/calibration.py`.
- Sending a map (`PUT /api/v1/spatial-map`) first saves the controller's
  current map on the phone; "Restore the previous map" writes it back.
- Android asks for the camera permission on first use.

On the phone a 2D scan found 375 of 395 LEDs. The 3D scan, the calibration
result and the map write were not checked on the controller.

## Stage 5

- New garland setup ("Set up a new garland" in the garland list). A
  controller that cannot reach Wi‑Fi opens the `GyverTwink Setup` access
  point a minute after start, for 5 minutes (`firmware/include/setup_portal.h`).
- The app asks Android to join that network (`WifiNetworkSpecifier`, Android
  10+, the system shows its own dialog) and binds itself to it, as it has no
  internet. The setup network password is needed only if the firmware was
  built with `GT_SETUP_PASSWORD`; with `GT_SETUP_OPEN_AP` leave it empty.
- It reads the one-time nonce from `/setup`, shows the networks the
  controller sees (`/setup/networks`), and posts the home network name and
  password as the portal form does. The password is not stored on the phone.
- It then returns to the home network, waits for the controller to connect,
  scans the subnet for a controller not yet saved and opens the token form.
- The launcher icon is the Home Assistant brand icon.

Not yet verified with a controller in setup mode.

## Shared code with Studio

`npm run sync-studio` copies `advanced-options.mjs`, `i18n.mjs`, `range.mjs`,
`vision.mjs` and the locales from `custom_components/gyvertwink_custom/frontend`
to `.studio/` (git-ignored). They are served and shipped unbundled at
`/studio/`. App-only strings are in `src/locales/`.

## Development on a PC

```powershell
cd mobile
npm install
$env:LUMAFIR_LOCAL_CONFIG = "D:\path\to\firmware\include\local_config.h"   # optional
npm run dev
```

The browser cannot call the controller (no CORS), so the Vite dev server
forwards `/__device/<private-ip>/…` to the controller and `/__net` reports the
PC's LAN address for discovery. With `LUMAFIR_LOCAL_CONFIG` set, the token
fields accept the placeholders `@local_config:GT_API_TOKEN#dev-only` and
`@local_config:GT_CALIBRATION_TOKEN#dev-only`; the dev server substitutes the
real values, so they never reach the browser. None of this is in the app build.

`npm test` runs the unit tests, `npm run build` type-checks and builds.

## Android build

Requires JDK 21 and the Android SDK (platform 37, build-tools 37).

```powershell
cd mobile
npm run android            # web build + cap sync
cd android
./gradlew assembleDebug    # app/build/outputs/apk/debug/app-debug.apk
```

The app talks to the controller through Capacitor's native HTTP, so plain HTTP
on the LAN works (`network_security_config.xml` allows cleartext). The
`LumaNet` plugin (`LumaNetPlugin.java`) reports the phone's Wi‑Fi IPv4 address
for discovery. App data is excluded from Android backup.
