#pragma once

#include <ArduinoJson.h>
#include <stdint.h>

namespace gyvertwink {
enum class Effect : uint8_t { Solid, Rainbow, Gradient, Noise, DepthWave, Twinkle, Ring, Paint, Snowfall, Fire, Spiral, Snake, Count };
constexpr uint8_t effectCount = static_cast<uint8_t>(Effect::Count);
constexpr const char* effectIds[effectCount] = {
    "solid", "rainbow", "gradient", "noise", "depth_wave", "twinkle", "ring", "paint", "snowfall", "fire", "spiral", "snake",
};

struct LightState {
    bool on = false;
    uint8_t brightness = 128;
    Effect effect = Effect::Solid;
};

inline const char* effectId(Effect effect) {
    return effectIds[static_cast<uint8_t>(effect)];
}

template<typename Value>
inline bool readEffect(const Value& value, Effect& effect) {
    for (uint8_t i = 0; i < effectCount; ++i) {
        if (value == effectIds[i]) {
            effect = static_cast<Effect>(i);
            return true;
        }
    }
    return false;
}

inline bool applyPatch(JsonObjectConst patch, LightState& state) {
    if (patch.isNull() || patch.size() == 0) return false;
    LightState candidate = state;
    for (JsonPairConst item : patch) {
        const JsonString key = item.key();
        const JsonVariantConst value = item.value();
        if (key == "on" && value.is<bool>()) {
            candidate.on = value.as<bool>();
        } else if (key == "brightness" && value.is<uint8_t>() && value.as<uint8_t>() > 0) {
            candidate.brightness = value.as<uint8_t>();
        } else if (key == "effect") {
            if (!readEffect(value, candidate.effect)) return false;
        } else {
            return false;
        }
    }
    state = candidate;
    return true;
}

inline uint8_t outputLevel(uint8_t brightness, uint8_t limit) {
    const uint16_t level = (brightness * limit + 127) / 255;
    return level == 0 ? 1 : level;
}
}  // namespace gyvertwink
