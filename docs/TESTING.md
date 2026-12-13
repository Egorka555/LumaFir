# Verification

Build the public example with `pio run -d firmware -e esp8266_stock_timing`. The workflow runs portable C++ tests, an isolated Home Assistant Core 2026.11.2 integration smoke test with an emulated controller, calibration tests, JavaScript checks and a Git-history secret scan.

Run the Home Assistant checks in a separate Python 3.14 environment containing `homeassistant==2026.11.2` and `numpy==2.3.2`. Use `python tests/ha_smoke.py` and `python tests/calibration.py`. Backup-dependent calibration tests skip when the corresponding private fixture is absent.

The host tests for Fire, detailed Snowfall landings and effect timing take a path to a private 395-point geometry file. Each point has three bytes, X, Y and Z, in the firmware renderer's coordinate order. The optional argument for `tests/three_effects/integration.cpp` is a different fixture, a private Flash journal extract starting at 0x300000 with populated map and schema 2 settings sectors. Keep real maps out of Git. The tests are run locally against the reference map before a release. Host render timings do not measure ESP8266 frame rates.

The rebuilt moving effects are covered by `moving_effects.cpp`, `moving_persistence.cpp`, `moving_performance.cpp`, `spiral_3d.cpp` and `spiral_options.cpp`. Run the persistence executable with a JSON output filename, then run `node tests/moving_frontend.mjs <that-file>` with jsdom 26.1.0 available under `JSDOM_ROOT` (a directory containing node_modules). CI performs these steps. See the [implementation and acceptance report](MOVING_EFFECTS.md). These tests use synthetic geometry and a loopback Home Assistant instance; physical acceptance remains pending.
