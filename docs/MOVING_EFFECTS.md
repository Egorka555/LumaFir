# Snake and 3D Spiral: implementation and verification

Developed for [issue #3](https://github.com/Egorka555/LumaFir/issues/3) and [issue #4](https://github.com/Egorka555/LumaFir/issues/4) on the `feature/snake-spiral-rebuild` branch. Firmware 0.6.0, integration 0.8.1.

**Status: firmware 0.6.0 was installed on the ESP8266 with the owner's permission and the API checks on the device passed. The interface is updated. Visual acceptance of the light output and a long run remain open.**

## Algorithms

| Requirement | Implementation |
| --- | --- |
| Snake along the cable | LED indices, two independent opposing streams; motion wraps around the ends of the array. Forward/reverse direction, sharp/sub-pixel transition, even/fading tail. |
| Independent snakes | Length 1–395 LEDs, speed 0–395 LEDs/s, 1–5 snakes per stream, spacing 0–395 LEDs; 0 means evenly spread. Colour, palette or colour change per pass, separately for each stream. |
| Background | Colour and brightness 0–100 %, separate from the overall hardware brightness limit. |
| Encounters | Pass through with blending/priority, bounce with a flash, explosion, random choice among the selected variants. Repeated collisions and several encounters in one frame. |
| Firework | Shared bounded component: colour, 100–10000 ms, intensity 0–100 %, radius 1–100 %, up to 40 sparks, speed 1–100 %, fade 0–100 %, pause afterwards 0–10000 ms. By default all streams stop moving. After the explosion the streams resume from their start positions. |
| True XYZ | The firework projects spatial particles onto the real LEDs. Without a valid 3D map, Snake uses an explicitly described 1D explosion along the cable. |
| Spiral | Height and azimuth relative to the centre of the XYZ map, 1–15 turns; the wiring order plays no part in choosing the path. The centre/axis come from the bounds of the stored coordinates, because the map format stores only XYZ. |
| Four modes | Running segment, solid rotating spiral, opposing streams with interactions, double fill. |
| Spiral parameters | Length/thickness 1–100 %, 1–5 segments/tracks per stream, separate spacing; speed 0–200 % of the height per second, rotation 0–360°/s; independent colours, speeds and smoothness, tail fade, trail and its brightness, rainbow/palette, direction of motion and rotation. |
| Placement | Synchronous/independent speed, symmetry or manual phase. For running opposing streams the phase shifts the start along the common helical path; for the solid/fill pattern it is the angular offset of the ribbons. |
| Crossings | Nearest ribbon, priority of the first/second, blending. Double fill runs without collisions. |
| Endings | Static hold → fade out → repeat; rotation → fade out → repeat; rotation → reverse unwinding → repeat; endless rotation; continuous recolouring with new pairs. |
| Hold | Any whole number of seconds from 0 to 30. For the first three endings a separate real fade-out interval of 100–3000 ms, including a hold of 0. |
| Recolouring | After the first build, a new wave runs bottom to top, the opposing one the other way. Each LED keeps its old colour until the wave arrives. Automatic contrasting pairs or a manual cycle of 4/6/8 colours; contrast is checked within the new pair and against both previous colours. |
| No map | Spiral is unavailable without a 3D map with spatial volume; no fake index-based spiral is started. Empty sectors of the map are not filled with invented LEDs. |
| HA | Both effects in the existing catalogue. The main settings are visible; the advanced ones are split into geometry, colours, opposing stream, ending and firework. Fields, names and hints in RU/LT/EN are checked against the JSON the firmware generates. |
| Autonomy | Computed on the ESP8266; preview, ten presets per effect, playlists, schedule, saved settings. |

## Data safety and memory

The existing numeric IDs 0–10 are kept; Snake is added as ID 11. The previous spiral is replaced under its old ID, so references from playlists and favourites still work.

Old V3/V4/V5 settings, Wi‑Fi parameters, palettes, playlists, schedule, favourites and earlier effects migrate to V6. Values of the old percentage spiral speed are converted to the new physical units. The old V4/V5 spiral banks are read separately. The old sectors stay untouched; the migration does not rewrite the map. API tokens stay in the private build profile; the algorithms do not change them.

New sector pairs: V6 settings `0x330000`, spiral presets `0x332000`, snake presets `0x334000`. They apply only to the verified 4 MiB profile with reserved raw sectors. No other file system may occupy these addresses. The journal refuses to write over foreign data. `erase_flash` is not used.

The algorithms' working state is kept in a union: each normal/preview renderer holds only the active effect. One renderer takes 2392 bytes, two take 4784 bytes. The synchronous journals share one sector buffer. The number of streams, particles and explosion centres is bounded; up to five centres are kept at once, with a total budget of 40 sparks. The overall brightness limit `GT_LED_MAX_LEVEL` applies after blending and the firework.

A full spiral bank takes 9991 bytes of JSON, a snake bank 6671 bytes with the test names. Responses carry one preset at a time. On restore, the integration checks each preset with its own small request, then uses `begin → stage × 10 → commit`. Flash does not change before commit; commit makes one journal write and checks all ten slots, that the bank is current and the palette. An unfinished transfer expires after 30 seconds. The old protocol stays for earlier firmware. Restoring the whole library from several banks is still a separate operation per bank.

## Checks

- Portable C++11 tests: all interactions, random choice only among the allowed ones, repeated passes and explosions, several streams, clock overflow, directions, sub-pixel motion, 1D fallback; four spatial modes, five endings and holds of 0/5/10/30 s over several cycles.
- Permuting the cable indices does not change the spatial spiral pattern. Missing/degenerate maps and contrast cycles are checked.
- JSON parameters of both effects, ranges, ten presets, old schemas, interrupted flash write, shared journal buffer, bank transfer and conflicts, switching between all earlier complex effects and copying the preview.
- Local HA Core 2026.11.2 with a controller emulator: catalogue, both effects, all modes/endings through preview, individual presets, backup/restore and playlists; standard attribute translations.
- DOM test of the editor on jsdom: every parameter from the firmware JSON has a field; translations and hints in three languages; five endings, ranges, visibility, an empty set of random interactions is refused.
- ESP8266 build with the stock timing and a synthetic full profile: RAM 58044/81920 bytes, Flash 423128/1044464 bytes. The profile holds random test data and is not meant for installation. The public example has empty credentials and is not a private working firmware either.
- Host benchmark: 395 LEDs, 600 frames per scenario, up to 5+5 streams and 40 sparks; measured average computation 13–50 µs/frame on a computer. This is **not ESP8266 FPS** and not a measure of Wi‑Fi latency.

## Check of the installed version, 29 November 2026

The private firmware was installed over the air; the bootloader confirmed the SHA-256 and every block; version 0.6.0 and the existing API/technical tokens were confirmed after the restart. The flash was not fully erased. Private build: RAM 58124 bytes, Flash 423448 bytes, image size 427600 bytes.

Before installation the map, settings, schedule, library and all preset banks were saved; the previous integration and configuration.yaml were saved separately on HA. After the restart the map, playlists, schedule, library and the banks of the earlier effects matched the backup. Spiral presets were migrated with their names. Active playlist 1 was kept; after the restart its position starts from the first step.

On the ESP, 15 short previews ran: all four snake interactions, four spatial modes and five spiral endings with a hold of zero. For the load test 5+5 streams and 40 sparks were enabled; overall brightness was temporarily lowered to 24/255, then returned to the original 163/255. The previews were cancelled and the previous playlist resumed. Writing/reading a temporary preset in an empty slot, deleting it and a bank restore transaction without changing the contents were checked.

During these scenarios the API answered in 94–234 ms, with about 15 KB of free heap. For the fill/solid spiral a frame interval of about 33 ms (about 30 FPS) was measured; in the heaviest opposing modes up to 60 ms (about 17 FPS). This is a real limit of the maximum load on the ESP8266. No hangs or API loss were seen in the short run.

In the browser, the Russian name for Snake was confirmed directly in the Control → Effect list. During the check, the snake colour/opposing stream labels were fixed and the separate ring count label restored. No camera was used to judge the real light output: API answers and software tests do not replace visual acceptance of the endings and the firework.

## Before declaring full physical readiness

Installation and the first API check are done. What remains is judging all modes and endings by eye on the 395 LEDs, and a long run logging the minimum heap, latency and stability. The appearance of the light is not declared confirmed from API answers alone.
