#pragma once

#include "playback.h"

namespace gyvertwink {
inline uint32_t packColor(gt_three::Rgb color) {
    return (uint32_t(color.r) << 16) | (uint32_t(color.g) << 8) | color.b;
}

struct OptionsWriter {
    JsonObject object;

    template<typename T>
    bool number(const char* key, T value, uint16_t, uint16_t) {
        object[key] = static_cast<uint16_t>(value);
        return true;
    }

    bool contrast(const gt_three::PaintOptions& paint) {
        return number("contrast", paint.contrast(), 0, 100);
    }

    bool flag(const char* key, bool value) {
        object[key] = value;
        return true;
    }

    bool color(const char* key, gt_three::Rgb value) {
        object[key] = packColor(value);
        return true;
    }

    bool colors(const char* key, const gt_three::Rgb* values, uint8_t count) {
        auto array = object[key].to<JsonArray>();
        for (uint8_t i = 0; i < count; ++i) array.add(packColor(values[i]));
        return true;
    }
};

struct OptionsReader {
    JsonObjectConst object;
    size_t seen = 0;

    explicit OptionsReader(JsonObjectConst value) : object(value) {}

    template<typename T>
    bool number(const char* key, T& field, uint16_t min, uint16_t max) {
        const auto value = object[key];
        if (value.isUnbound()) return true;
        ++seen;
        if (!value.is<uint16_t>()) return false;
        const auto n = value.as<uint16_t>();
        if (n < min || n > max) return false;
        field = static_cast<T>(n);
        return true;
    }

    bool contrast(gt_three::PaintOptions& paint) {
        if (object["contrast"].isUnbound()) return true;
        auto value = paint.contrast();
        if (!number("contrast", value, 0, 100)) return false;
        paint.contrastEncoded = value + 1;
        return true;
    }

    bool flag(const char* key, bool& field) {
        const auto value = object[key];
        if (value.isUnbound()) return true;
        ++seen;
        if (!value.is<bool>()) return false;
        field = value.as<bool>();
        return true;
    }

    static bool readColor(JsonVariantConst value, gt_three::Rgb& field) {
        if (!value.is<uint32_t>()) return false;
        const auto rgb = value.as<uint32_t>();
        if (rgb > 0xffffffUL) return false;
        field = gt_three::Rgb(rgb >> 16, rgb >> 8, rgb);
        return true;
    }

    bool color(const char* key, gt_three::Rgb& field) {
        const auto value = object[key];
        if (value.isUnbound()) return true;
        ++seen;
        return readColor(value, field);
    }

    bool colors(const char* key, gt_three::Rgb* field, uint8_t& count) {
        const auto value = object[key];
        if (value.isUnbound()) return true;
        ++seen;
        const auto array = value.as<JsonArrayConst>();
        if (array.size() < 2 || array.size() > 8) return false;
        count = 0;
        for (const auto color : array) {
            if (!readColor(color, field[count++])) return false;
        }
        return true;
    }
};

template<typename Options, typename Handler>
bool visitAdvanced(Effect effect, Options& options, Handler& visit) {
    switch (effect) {
        case Effect::Ring: {
            auto& o = options.ring;
            return visit.color("background", o.background) && visit.color("ring", o.ring) &&
                   visit.number("count", o.count, 1, 3) && visit.flag("softEdge", o.softEdge) &&
                   visit.flag("breathe", o.breathe) && visit.number("minBrightness", o.minBrightness, 1, 100) &&
                   visit.number("maxBrightness", o.maxBrightness, 1, 100) &&
                   visit.number("breatheSpeed", o.breatheSpeed, 1, 100) && visit.flag("topIsLowY", o.topIsLowY) &&
                   o.minBrightness <= o.maxBrightness;
        }
        case Effect::Paint: {
            auto& o = options.paint;
            return visit.colors("colors", o.colors, o.colorCount) && visit.contrast(o) &&
                   visit.number("colorMode", o.colorMode, 0, 2) && visit.number("direction", o.direction, 0, 2) &&
                   visit.number("border", o.border, 0, 2) && visit.number("irregularity", o.irregularity, 0, 100) &&
                   visit.flag("softEdge", o.softEdge) && visit.number("blendWidth", o.blendWidth, 1, 100) &&
                   visit.number("holdSeconds", o.holdSeconds, 0, 3600) && visit.flag("topIsLowY", o.topIsLowY);
        }
        case Effect::Fire: {
            auto& o = options.fire;
            return visit.number("height", o.height, 1, 100) && visit.number("intensity", o.intensity, 0, 100) &&
                   visit.number("flicker", o.flicker, 0, 100);
        }
        case Effect::Snowfall: {
            auto& o = options.snow;
            return visit.number("run", o.run, 0, 2) && visit.number("clear", o.clear, 0, 4) &&
                   visit.number("flake", o.flake, 0, 1) && visit.color("falling", o.falling) &&
                   visit.color("accumulated", o.accumulated) && visit.number("intensity", o.intensity, 1, 100) &&
                   visit.number("fallSpeed", o.fallSpeed, 1, 100) && visit.number("fillSpeed", o.fillSpeed, 1, 100) &&
                   visit.number("clearSpeed", o.clearSpeed, 1, 100) && visit.flag("sway", o.sway) &&
                   visit.flag("topIsLowY", o.topIsLowY);
        }
        case Effect::Spiral: {
            auto& o = options.spiral;
            return visit.color("first", o.first) && visit.color("second", o.second) &&
                   visit.color("background", o.background) &&
                   visit.colors("colors", o.colors, o.colorCount) &&
                   visit.number("mode", o.mode, 0, 3) && visit.number("finish", o.finish, 0, 4) &&
                   visit.number("turns", o.turns, 1, 15) && visit.number("width", o.width, 1, 100) &&
                   visit.number("widthSecond", o.widthSecond, 1, 100) &&
                   visit.number("length", o.length, 1, 100) &&
                   visit.number("lengthSecond", o.lengthSecond, 1, 100) &&
                   visit.number("count", o.count, 1, 5) &&
                   visit.number("speedSecond", o.speedSecond, 0, 100) &&
                   visit.number("rotationSpeed", o.rotationSpeed, 0, 100) &&
                   visit.number("holdSeconds", o.holdSeconds, 0, 30) &&
                   visit.number("phaseOffset", o.phaseOffset, 0, 100) &&
                   visit.number("collision", o.collision, 0, 3) &&
                   visit.number("sparkCount", o.sparkCount, 0, 40) &&
                   visit.number("sparkDuration", o.sparkDuration, 1, 100) &&
                   visit.flag("smooth", o.smooth) &&
                   visit.flag("stepMotion", o.stepMotion) &&
                   visit.flag("rainbow", o.rainbow) &&
                   visit.flag("trail", o.trail) &&
                   visit.flag("secondEnabled", o.secondEnabled) &&
                   visit.flag("synchronous", o.synchronous) &&
                   visit.flag("symmetric", o.symmetric) &&
                   visit.flag("topIsLowY", o.topIsLowY) &&
                   visit.flag("reverseRotation", o.reverseRotation) &&
                   visit.flag("autoColors", o.autoColors) &&
                   visit.number("spacing", o.spacing, 0, 100) &&
                   visit.number("crossing", o.crossing, 0, 3) &&
                   visit.number("contrast", o.contrast, 0, 100) &&
                   visit.number("trailBrightness", o.trailBrightness, 0, 100) &&
                   visit.flag("pauseOnCollision", o.pauseOnCollision);
        }
        default:
            return false;
    }
}

inline bool readAdvanced(JsonObjectConst input, Effect effect, AdvancedOptions& options, EffectSettings& settings) {
    if (input.isNull()) return false;
    OptionsReader reader(input);
    if (!visitAdvanced(effect, options, reader)) return false;
    if (effect == Effect::Spiral && !gt_spiral::validColorCycle(options.spiral)) return false;
    if (effect == Effect::Fire && !input["sparks"].isUnbound()) {
        uint8_t sparks = 0;
        if (!reader.number("sparks", sparks, 0, gt_fire::maxSparks)) return false;
        settings.scale = sparks + 1U;
    }
    return reader.seen == input.size();
}

inline void writeAdvanced(JsonObject output, Effect effect, const AdvancedOptions& options, const EffectSettings& settings) {
    OptionsWriter writer{output};
    visitAdvanced(effect, options, writer);
    if (effect == Effect::Fire) output["sparks"] = gt_fire::sparkCount(settings.scale);
}
}  // namespace gyvertwink
