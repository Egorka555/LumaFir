#pragma once

#include <FastLED.h>

#include "playback.h"
#include "spatial_map.h"

namespace gyvertwink {
struct CatalogItem {
    const char* category;
    const char* author;
    const char* version;
    const char* description;
    uint8_t dimensions;
};

constexpr CatalogItem catalog[effectCount] = {
    {"basic", "LumaFir", "0.1", "Steady light with a single color.", 0},
    {"linear", "LumaFir", "0.1", "A color band that travels along the wire.", 0},
    {"spatial", "AlexGyver", "1.2", "A moving diagonal gradient across the mapped LEDs.", 2},
    {"spatial", "AlexGyver", "1.2", "Coherent Perlin noise animated across the mapped LEDs.", 2},
    {"spatial", "LumaFir", "0.4", "Waves travel through the depth of the spatial map.", 3},
    {"linear", "Mark Kriegsman / FastLED", "0.4", "Independent pulses twinkle across individual LEDs.", 0},
    {"spatial", "LumaFir", "0.5", "Colored rings travel along the height of the tree.", 3},
    {"spatial", "LumaFir", "0.5", "A moving front repaints the tree in successive colors.", 3},
    {"spatial", "LumaFir", "0.5", "Falling particles and optional accumulating snow.", 3},
    {"spatial", "LumaFir", "0.5.3", "Independent tongues of fire rise from the base.", 3},
    {"spatial", "LumaFir", "0.8", "3D helix snakes, rotation and contrasting repaint.", 3},
    {"linear", "LumaFir", "0.8", "Cable-order snakes with independent opposing streams and mapped fireworks.", 0},
};

inline const CatalogItem& catalogItem(Effect effect) {
    return catalog[static_cast<uint8_t>(effect)];
}

inline CRGB paletteColor(const Preferences& config, uint8_t id, uint8_t position) {
    if (id == 1) return CHSV(position, 255, 255);
    if (id == 2) return position < 128
        ? blend(CRGB(0, 32, 96), CRGB(34, 225, 145), position * 2)
        : blend(CRGB(34, 225, 145), CRGB(138, 72, 230), (position - 128) * 2);
    if (id == 3) return position < 128
        ? blend(CRGB(24, 1, 12), CRGB(230, 25, 0), position * 2)
        : blend(CRGB(230, 25, 0), CRGB(255, 223, 103), (position - 128) * 2);
    if (id <= builtinPalettes || !validPaletteId(config, id)) return CRGB::White;
    const auto& palette = config.palettes[id - builtinPalettes - 1];
    const auto sample = sampleCustomPalette(palette, position);
    const auto& a = palette.stops[sample.left];
    const CRGB first(a.red, a.green, a.blue);
    if (!sample.mix) return first;
    const auto& b = palette.stops[sample.right];
    const CRGB last(b.red, b.green, b.blue);
    return sample.mix == 255 ? last : blend(first, last, sample.mix);
}

// Gradient and coherent noise follow the algorithms in AlexGyver/GyverTwink v1.2
// (MIT). Twinkle uses the independent per-pixel clocks of Mark Kriegsman's
// FastLED TwinkleFOX (MIT), adapted to the shared renderer and palette data.
inline CRGB renderPixel(
    Effect effect, const EffectSettings& settings, const Preferences& config,
    Coordinates point, uint16_t index, uint16_t count, uint16_t clock
) {
    const uint8_t phase = clock;
    uint8_t position = 0;
    uint8_t strength = 255;
    uint8_t defaultPalette = 1;
    switch (effect) {
        case Effect::Solid:
            return settings.palette ? paletteColor(config, settings.palette, 128) : CRGB::White;
        case Effect::Rainbow:
            position = phase + (256UL * index * settings.scale) / (count * 100UL);
            break;
        case Effect::Gradient:
            position = diagonalPalettePosition(
                phase, (uint16_t(point.x + point.y) * settings.scale) / 100U, settings.reverse
            );
            defaultPalette = 2;
            break;
        case Effect::Noise:
            position = inoise8(uint16_t(point.x) * settings.scale / 4,
                               uint16_t(point.y) * settings.scale / 4,
                               clock);
            defaultPalette = 3;
            break;
        case Effect::DepthWave:
            position = phase + (uint16_t(point.z + point.y / 4) * settings.scale) / 100U;
            strength = triwave8(position);
            defaultPalette = 2;
            break;
        case Effect::Twinkle: {
            uint32_t seed = (uint32_t(index) + 1) * 0x9e3779b9UL;
            seed ^= seed >> 16;
            const uint16_t local = clock * (5 + (seed & 7)) + (seed >> 8);
            const uint8_t cycle = local;
            strength = cycle < 64 ? cycle * 4 : 255 - ((cycle - 64) * 255U) / 191;
            const uint8_t density = (uint16_t(settings.scale) * 160U) / 100U;
            if (((seed + (local >> 8) * 37U) & 255) > density) strength = 0;
            position = seed >> 16;
            defaultPalette = 3;
            break;
        }
        default:
            return CRGB::Black;
    }
    CRGB color = paletteColor(config, settings.palette ? settings.palette : defaultPalette, position);
    if (strength != 255) color.nscale8(strength);
    return color;
}
}  // namespace gyvertwink
