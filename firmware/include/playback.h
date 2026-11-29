#pragma once

#include <string.h>
#include <stddef.h>

#include "light_state.h"
#include "weekly_schedule.h"
#include "fire_render.h"
#include "spatial_spiral.h"
#include "snake.h"

namespace gyvertwink {
// 100% matches GyverTwink's 12 phase steps per 30 ms.
constexpr uint32_t phaseWrap = 65536000UL;

constexpr uint32_t phaseDelta(uint32_t elapsedMs, uint8_t speed) {
    return (uint64_t(elapsedMs) * speed * 4U) % phaseWrap;
}

constexpr uint32_t advancePhase(uint32_t phase, uint32_t elapsedMs, uint8_t speed, bool reverse = false) {
    return (reverse ? phase + phaseWrap - phaseDelta(elapsedMs, speed)
                    : phase + phaseDelta(elapsedMs, speed)) % phaseWrap;
}

// Mirror the diagonal in space so that each LED sees the same color sequence.
constexpr uint8_t diagonalPalettePosition(uint8_t phase, uint16_t offset, bool reverse) {
    return uint8_t(reverse ? phase - offset : phase + offset);
}

constexpr uint8_t playlistCount = 4;
constexpr uint8_t playlistSteps = 12;
constexpr uint16_t maxHoldSeconds = 3600;
constexpr uint16_t maxTransitionMs = 5000;
constexpr uint8_t builtinPalettes = 3;
constexpr uint8_t customPalettes = 4;
constexpr uint8_t paletteStops = 8;
constexpr uint8_t presetCount = 6;

struct ColorStop {
    uint8_t position;
    uint8_t red;
    uint8_t green;
    uint8_t blue;
};

struct Palette {
    char name[25] = {};
    ColorStop stops[paletteStops] = {};
    uint8_t count = 0;
    bool stepped = false;
};

struct PaletteSample {
    uint8_t left;
    uint8_t right;
    uint8_t mix;
};

constexpr bool useRightStop(uint8_t start, uint8_t end, uint8_t position) {
    return 2U * position >= uint16_t(start) + end;
}

inline PaletteSample sampleCustomPalette(const Palette& palette, uint8_t position) {
    uint8_t right = 1;
    while (right < palette.count - 1 && position >= palette.stops[right].position) ++right;
    const uint8_t left = right - 1;
    const uint8_t start = palette.stops[left].position;
    const uint8_t end = palette.stops[right].position;
    if (palette.stepped) {
        // Each stop owns the positions closest to it, including both endpoint colors.
        const uint8_t nearest = useRightStop(start, end, position) ? right : left;
        return {nearest, nearest, 0};
    }
    const uint8_t mix = (uint16_t(position - start) * 255U) / (end - start);
    return {left, right, mix};
}

struct EffectSettings {
    uint8_t speed = 50;
    uint8_t scale = 100;
    bool reverse = false;
    uint8_t palette = 0;
};

struct Preset {
    EffectSettings settings;
    char name[25] = {};
    Effect effect = Effect::Solid;
};

struct Cue {
    Effect effect = Effect::Solid;
    uint16_t seconds = 0;
    bool favorite = false;
    bool excluded = false;
};

struct Playlist {
    Cue cues[playlistSteps];
    uint16_t seconds = 30;
    uint16_t transitionMs = 0;
    uint8_t count = 0;
    bool shuffle = false;
    bool favoritesOnly = false;
};

struct LegacyPreferences {
    LightState light;
    struct { uint8_t speed, scale; bool reverse; } settings[2];
    Playlist playlists[playlistCount];
    Schedule schedule;
    char wifiSsid[33] = "";
    char wifiPassword[65] = "";
    uint8_t active = 0;
    bool paused = false;
};
static_assert(sizeof(LegacyPreferences) == 552, "0.3 journal layout changed");

struct Preferences044 {
    LightState light;
    EffectSettings settings[6];
    Playlist playlists[playlistCount];
    Schedule schedule;
    char wifiSsid[33] = {};
    char wifiPassword[65] = {};
    uint8_t active = 0;
    bool paused = false;
    Palette palettes[customPalettes];
    Preset presets[presetCount];
    uint8_t favorites = 0;
};

static_assert(sizeof(Preferences044) == 988 && offsetof(Preferences044, settings) == 3 &&
              offsetof(Preferences044, playlists) == 28 && offsetof(Preferences044, schedule) == 348 &&
              offsetof(Preferences044, wifiSsid) == 470 && offsetof(Preferences044, wifiPassword) == 503 &&
              offsetof(Preferences044, active) == 568 && offsetof(Preferences044, paused) == 569 &&
              offsetof(Preferences044, palettes) == 570 && offsetof(Preferences044, presets) == 806 &&
              offsetof(Preferences044, favorites) == 986, "0.4.4 journal layout changed");

struct AdvancedOptions052 {
    gt_three::RingOptions ring;
    gt_three::PaintOptions paint;
    gt_three::SnowOptions snow;
};

struct AdvancedOptionsV3 {
    gt_three::RingOptions ring;
    gt_three::PaintOptions paint;
    gt_three::SnowOptions snow;
    gt_fire::Options fire;
};
struct AdvancedOptionsV4 {
    gt_three::RingOptions ring;
    gt_three::PaintOptions paint;
    gt_three::SnowOptions snow;
    gt_fire::Options fire;
    gt_spiral::OptionsV4 spiral;
};
struct AdvancedOptionsV5 {
    gt_three::RingOptions ring;
    gt_three::PaintOptions paint;
    gt_three::SnowOptions snow;
    gt_fire::Options fire;
    gt_spiral::OptionsV5 spiral;
};
struct AdvancedOptions {
    gt_three::RingOptions ring;
    gt_three::PaintOptions paint;
    gt_three::SnowOptions snow;
    gt_fire::Options fire;
    gt_spiral::Options spiral;
    gt_snake::Options snake;
};

template<uint8_t Effects, typename Options>
struct PreferencesFor {
    LightState light;
    EffectSettings settings[Effects];
    Playlist playlists[playlistCount];
    Schedule schedule;
    char wifiSsid[33] = {};
    char wifiPassword[65] = {};
    uint8_t active = 0;
    bool paused = false;
    Palette palettes[customPalettes];
    Preset presets[presetCount];
    uint16_t favorites = 0;
    Options advanced;
    AdvancedOptions052 presetOptions[presetCount];

    PreferencesFor() { settings[static_cast<uint8_t>(Effect::Ring)].scale = 30; }
};
using Preferences052 = PreferencesFor<9, AdvancedOptions052>;
using PreferencesV3 = PreferencesFor<10, AdvancedOptionsV3>;
using PreferencesV4 = PreferencesFor<11, AdvancedOptionsV4>;
using PreferencesV5 = PreferencesFor<11, AdvancedOptionsV5>;
using Preferences = PreferencesFor<effectCount, AdvancedOptions>;
static_assert(sizeof(AdvancedOptions052) == 68 && sizeof(Preferences052) == 1476 &&
              offsetof(Preferences052, favorites) == 998 && offsetof(Preferences052, advanced) == 1000,
              "ESP8266 0.5.2 journal layout changed");

inline AdvancedOptions expandOptions(const AdvancedOptions052& source) {
    return {source.ring, source.paint, source.snow, gt_fire::Options{}, gt_spiral::Options{}, gt_snake::Options{}};
}

inline AdvancedOptions052 legacyOptions(const AdvancedOptions& source) {
    return {source.ring, source.paint, source.snow};
}

inline void migrateV5(const PreferencesV5& source, Preferences& target) {
    target.light = source.light;
    memcpy(target.settings, source.settings, sizeof(source.settings));
    memcpy(target.playlists, source.playlists, sizeof(source.playlists));
    target.schedule = source.schedule;
    memcpy(target.wifiSsid, source.wifiSsid, sizeof(source.wifiSsid));
    memcpy(target.wifiPassword, source.wifiPassword, sizeof(source.wifiPassword));
    target.active = source.active;
    target.paused = source.paused;
    memcpy(target.palettes, source.palettes, sizeof(source.palettes));
    memcpy(target.presets, source.presets, sizeof(source.presets));
    target.favorites = source.favorites;
    target.advanced.ring = source.advanced.ring;
    target.advanced.paint = source.advanced.paint;
    target.advanced.snow = source.advanced.snow;
    target.advanced.fire = source.advanced.fire;
    gt_spiral::migrateOptionsV5(source.advanced.spiral, target.advanced.spiral);
    target.advanced.spiral.travelSpeed = gt_spiral::legacySpeed(source.settings[10].speed);
    target.advanced.spiral.reverseDirection = source.settings[10].reverse;
    memcpy(target.presetOptions, source.presetOptions, sizeof(source.presetOptions));
}

inline void migrateV4(const PreferencesV4& source, Preferences& target) {
    target.light = source.light;
    memcpy(target.settings, source.settings, sizeof(source.settings));
    memcpy(target.playlists, source.playlists, sizeof(source.playlists));
    target.schedule = source.schedule;
    memcpy(target.wifiSsid, source.wifiSsid, sizeof(source.wifiSsid));
    memcpy(target.wifiPassword, source.wifiPassword, sizeof(source.wifiPassword));
    target.active = source.active;
    target.paused = source.paused;
    memcpy(target.palettes, source.palettes, sizeof(source.palettes));
    memcpy(target.presets, source.presets, sizeof(source.presets));
    target.favorites = source.favorites;
    target.advanced.ring = source.advanced.ring;
    target.advanced.paint = source.advanced.paint;
    target.advanced.snow = source.advanced.snow;
    target.advanced.fire = source.advanced.fire;
    gt_spiral::migrateOptionsV4(source.advanced.spiral, target.advanced.spiral);
    target.advanced.spiral.travelSpeed = gt_spiral::legacySpeed(source.settings[10].speed);
    target.advanced.spiral.reverseDirection = source.settings[10].reverse;
    memcpy(target.presetOptions, source.presetOptions, sizeof(source.presetOptions));
}

inline void migrateV3(const PreferencesV3& source, Preferences& target) {
    target.light = source.light;
    memcpy(target.settings, source.settings, sizeof(source.settings));
    memcpy(target.playlists, source.playlists, sizeof(source.playlists));
    target.schedule = source.schedule;
    memcpy(target.wifiSsid, source.wifiSsid, sizeof(source.wifiSsid));
    memcpy(target.wifiPassword, source.wifiPassword, sizeof(source.wifiPassword));
    target.active = source.active;
    target.paused = source.paused;
    memcpy(target.palettes, source.palettes, sizeof(source.palettes));
    memcpy(target.presets, source.presets, sizeof(source.presets));
    target.favorites = source.favorites;
    target.advanced = {source.advanced.ring, source.advanced.paint,
                       source.advanced.snow, source.advanced.fire, gt_spiral::Options{}, gt_snake::Options{}};
    memcpy(target.presetOptions, source.presetOptions, sizeof(source.presetOptions));
}
inline void migrate052(const Preferences052& source, Preferences& target) {
    target.light = source.light;
    memcpy(target.settings, source.settings, sizeof(source.settings));
    memcpy(target.playlists, source.playlists, sizeof(source.playlists));
    target.schedule = source.schedule;
    memcpy(target.wifiSsid, source.wifiSsid, sizeof(source.wifiSsid));
    memcpy(target.wifiPassword, source.wifiPassword, sizeof(source.wifiPassword));
    target.active = source.active;
    target.paused = source.paused;
    memcpy(target.palettes, source.palettes, sizeof(source.palettes));
    memcpy(target.presets, source.presets, sizeof(source.presets));
    target.favorites = source.favorites;
    target.advanced = expandOptions(source.advanced);
    memcpy(target.presetOptions, source.presetOptions, sizeof(source.presetOptions));
}

constexpr bool hasAdvancedOptions(Effect effect) {
    return effect >= Effect::Ring && effect < Effect::Count;
}

inline void migrate044(const Preferences044& source, Preferences& target) {
    target.light = source.light;
    for (uint8_t i = 0; i < 6; ++i) target.settings[i] = source.settings[i];
    for (uint8_t i = 0; i < playlistCount; ++i) target.playlists[i] = source.playlists[i];
    target.schedule = source.schedule;
    memcpy(target.wifiSsid, source.wifiSsid, sizeof(target.wifiSsid));
    memcpy(target.wifiPassword, source.wifiPassword, sizeof(target.wifiPassword));
    target.active = source.active;
    target.paused = source.paused;
    for (uint8_t i = 0; i < customPalettes; ++i) target.palettes[i] = source.palettes[i];
    for (uint8_t i = 0; i < presetCount; ++i) target.presets[i] = source.presets[i];
    target.favorites = source.favorites;
}

inline bool validPaletteId(const Preferences& config, uint8_t id) {
    return id <= builtinPalettes ||
           (id <= builtinPalettes + customPalettes && config.palettes[id - builtinPalettes - 1].count);
}

inline bool validSettings(const Preferences& config, const EffectSettings& value) {
    return value.speed <= 100 && value.scale > 0 && value.scale <= 100 &&
           validPaletteId(config, value.palette);
}

inline void migrate(const LegacyPreferences& source, Preferences& target) {
    target.light = source.light;
    for (uint8_t i = 0; i < 2; ++i) {
        target.settings[i].speed = source.settings[i].speed;
        target.settings[i].scale = source.settings[i].scale;
        target.settings[i].reverse = source.settings[i].reverse;
    }
    for (uint8_t i = 0; i < playlistCount; ++i) target.playlists[i] = source.playlists[i];
    target.schedule = source.schedule;
    memcpy(target.wifiSsid, source.wifiSsid, sizeof(target.wifiSsid));
    memcpy(target.wifiPassword, source.wifiPassword, sizeof(target.wifiPassword));
    target.active = source.active;
    target.paused = source.paused;
}

inline bool playable(const Playlist& list, uint8_t index) {
    return index < list.count && !list.cues[index].excluded &&
           (!list.favoritesOnly || list.cues[index].favorite);
}

inline uint8_t firstPlayable(const Playlist& list) {
    for (uint8_t index = 0; index < list.count; ++index) {
        if (playable(list, index)) return index;
    }
    return playlistSteps;
}

inline bool valid(const Preferences& config) {
    if (config.light.brightness == 0 || config.light.effect >= Effect::Count ||
        config.active > playlistCount || !valid(config.schedule) ||
        config.wifiSsid[32] || config.wifiPassword[64]) return false;
    for (const auto& settings : config.settings) {
        if (!validSettings(config, settings)) return false;
    }
    for (const auto& palette : config.palettes) {
        if (!palette.count) continue;
        if (!palette.name[0] || palette.name[24] ||
            palette.count < 2 || palette.count > paletteStops ||
            palette.stops[0].position != 0 ||
            palette.stops[palette.count - 1].position != 255) return false;
        for (uint8_t i = 1; i < palette.count; ++i) {
            if (palette.stops[i].position <= palette.stops[i - 1].position) return false;
        }
    }
    for (const auto& preset : config.presets) {
        if (preset.name[0] && (preset.name[24] || preset.effect >= Effect::Count ||
            !validSettings(config, preset.settings))) return false;
    }
    for (const auto& list : config.playlists) {
        if (list.count > playlistSteps || !list.seconds || list.seconds > maxHoldSeconds ||
            list.transitionMs > maxTransitionMs) return false;
        for (uint8_t i = 0; i < list.count; ++i) {
            if (list.cues[i].effect >= Effect::Count ||
                list.cues[i].seconds > maxHoldSeconds) return false;
        }
    }
    return !config.active ||
           firstPlayable(config.playlists[config.active - 1]) < playlistSteps;
}

class Playback {
public:
    void reset(const Preferences& config, uint32_t now) {
        index_ = config.active ? firstPlayable(config.playlists[config.active - 1]) : 0;
        restartInterval(now);
        preview_ = false;
    }

    Effect effect(const Preferences& config) const {
        if (preview_) return previewEffect_;
        return config.active ? config.playlists[config.active - 1].cues[index_].effect
                             : config.light.effect;
    }

    void startPreview(Effect effect, uint32_t now, uint32_t durationMs) {
        if (!preview_) pausedAt_ = now;
        preview_ = true;
        previewEffect_ = effect;
        previewDeadline_ = now + durationMs;
    }

    bool endPreview(uint32_t now) {
        if (!preview_) return false;
        preview_ = false;
        started_ += now - pausedAt_;
        manuallyPausedAt_ += now - pausedAt_;
        return true;
    }

    bool previewing() const { return preview_; }
    uint8_t index() const { return index_; }
    void restartInterval(uint32_t now) {
        started_ = now;
        manuallyPausedAt_ = now;
    }

    void pause(uint32_t now) { manuallyPausedAt_ = now; }
    void resume(uint32_t now) { started_ += now - manuallyPausedAt_; }

    bool tick(const Preferences& config, uint32_t now, uint32_t randomValue) {
        if (preview_) {
            return static_cast<int32_t>(now - previewDeadline_) >= 0 && endPreview(now);
        }
        if (!config.light.on || !config.active || config.paused) return false;
        const auto& list = config.playlists[config.active - 1];
        const uint32_t seconds = list.cues[index_].seconds ? list.cues[index_].seconds
                                                         : list.seconds;
        if (now - started_ < seconds * 1000UL) return false;
        return step(config, now, 1, randomValue);
    }

    bool step(const Preferences& config, uint32_t now, int direction, uint32_t randomValue) {
        if (!config.active || preview_) return false;
        const auto& list = config.playlists[config.active - 1];
        uint8_t next = index_;
        if (list.shuffle && direction > 0) {
            uint8_t choices[playlistSteps];
            uint8_t count = 0;
            for (uint8_t i = 0; i < list.count; ++i) {
                if (playable(list, i) && list.cues[i].effect != list.cues[index_].effect) {
                    choices[count++] = i;
                }
            }
            if (!count) {
                for (uint8_t i = 0; i < list.count; ++i) {
                    if (i != index_ && playable(list, i)) choices[count++] = i;
                }
            }
            if (count) next = choices[randomValue % count];
        } else {
            do {
                next = (next + list.count + direction) % list.count;
            } while (!playable(list, next));
        }
        restartInterval(now);
        const bool changed = index_ != next;
        index_ = next;
        return changed;
    }

private:
    uint8_t index_ = 0;
    uint32_t started_ = 0;
    uint32_t pausedAt_ = 0;
    uint32_t manuallyPausedAt_ = 0;
    uint32_t previewDeadline_ = 0;
    bool preview_ = false;
    Effect previewEffect_ = Effect::Solid;
};
}  // namespace gyvertwink
