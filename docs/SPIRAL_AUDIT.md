# Replacing the previous spiral implementation

The current report on both effects and their checks: [Snake and 3D Spiral](MOVING_EFFECTS.md).

On the `feature/snake-spiral-rebuild` branch the previous `spiral_3d.h` was removed. The new algorithms are in `snake.h` and `spatial_spiral.h`. Only the frozen structures of the old settings were kept, to read V4/V5 and migrate presets.

Earlier measurements of version 0.5.14 do not confirm that the new implementation is correct. Firmware 0.6.0 was installed with the owner's permission; the results of the API check on a real ESP8266, data safety and the interface are in the current report. Visual acceptance and a long run remain open.
