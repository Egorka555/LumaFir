#pragma once

#include "playback_json.h"

namespace gyvertwink {
inline bool readName(JsonVariantConst value, char (&name)[25]) {
    const auto input = value.as<JsonString>();
    if (!input.size() || input.size() >= sizeof(name) ||
        strlen(input.c_str()) != input.size()) return false;
    memcpy(name, input.c_str(), input.size());
    name[input.size()] = '\0';
    return true;
}

inline bool readPalette(JsonObjectConst input, Palette& palette) {
    if (input.size() != 3 || !readName(input["name"], palette.name) ||
        !input["stepped"].is<bool>()) return false;
    const auto stops = input["stops"].as<JsonArrayConst>();
    if (stops.size() < 2 || stops.size() > paletteStops) return false;
    palette.stepped = input["stepped"].as<bool>();
    for (JsonObjectConst item : stops) {
        if (item.size() != 2 || !item["position"].is<uint8_t>() ||
            !item["rgb"].is<uint32_t>() || item["rgb"].as<uint32_t>() > 0xffffffUL) return false;
        const auto rgb = item["rgb"].as<uint32_t>();
        auto& stop = palette.stops[palette.count++];
        stop.position = item["position"].as<uint8_t>();
        stop.red = rgb >> 16;
        stop.green = rgb >> 8;
        stop.blue = rgb;
    }
    return true;
}

inline bool replaceEffectsLibrary(JsonObjectConst input, Preferences& config) {
    if (input.size() != 3) return false;
    const auto palettes = input["palettes"].as<JsonArrayConst>();
    const auto presets = input["presets"].as<JsonArrayConst>();
    const auto favorites = input["favorites"].as<JsonArrayConst>();
    if (palettes.isNull() || palettes.size() > customPalettes ||
        presets.isNull() || presets.size() > presetCount ||
        favorites.isNull() || favorites.size() > effectCount) return false;

    static Preferences candidate;
    candidate = config;
    for (auto& palette : candidate.palettes) palette = Palette{};
    for (auto& preset : candidate.presets) preset = Preset{};
    for (auto& options : candidate.presetOptions) options = AdvancedOptions052{};
    candidate.favorites = 0;
    uint8_t i = 0;
    for (const JsonVariantConst value : palettes) {
        if (!value.isNull() && !readPalette(value.as<JsonObjectConst>(), candidate.palettes[i])) return false;
        ++i;
    }
    i = 0;
    for (const JsonVariantConst value : presets) {
        auto& preset = candidate.presets[i];
        auto& options = candidate.presetOptions[i++];
        if (value.isNull()) continue;
        const auto item = value.as<JsonObjectConst>();
        if (item.size() != 3 || !readName(item["name"], preset.name) ||
            !readEffect(item["effect"], preset.effect) || preset.effect == Effect::Fire) return false;
        AdvancedOptions expanded;
        if (!patchEffectSettings(item["settings"].as<JsonObjectConst>(), preset.settings, preset.effect, &expanded)) return false;
        options = legacyOptions(expanded);
    }
    for (const JsonVariantConst value : favorites) {
        Effect effect;
        if (!readEffect(value, effect)) return false;
        candidate.favorites |= 1U << static_cast<uint8_t>(effect);
    }
    if (!valid(candidate)) return false;
    config = candidate;
    return true;
}

inline void writeSettings(JsonObject item, const EffectSettings& settings) {
    item["speed"] = settings.speed;
    item["scale"] = settings.scale;
    item["reverse"] = settings.reverse;
    item["palette"] = settings.palette;
}

inline void writeEffectsLibrary(JsonDocument& doc, const Preferences& config) {
    JsonArray palettes = doc["palettes"].to<JsonArray>();
    for (const auto& palette : config.palettes) {
        if (!palette.count) {
            palettes.add(nullptr);
            continue;
        }
        JsonObject item = palettes.add<JsonObject>();
        item["name"] = palette.name;
        item["stepped"] = palette.stepped;
        JsonArray stops = item["stops"].to<JsonArray>();
        for (uint8_t i = 0; i < palette.count; ++i) {
            const auto& stop = palette.stops[i];
            JsonObject value = stops.add<JsonObject>();
            value["position"] = stop.position;
            value["rgb"] = (uint32_t(stop.red) << 16) | (uint16_t(stop.green) << 8) | stop.blue;
        }
    }

    JsonArray presets = doc["presets"].to<JsonArray>();
    for (uint8_t i = 0; i < presetCount; ++i) {
        const auto& preset = config.presets[i];
        if (!preset.name[0]) {
            presets.add(nullptr);
            continue;
        }
        JsonObject item = presets.add<JsonObject>();
        item["name"] = preset.name;
        item["effect"] = effectId(preset.effect);
        auto settings = item["settings"].to<JsonObject>();
        writeSettings(settings, preset.settings);
        if (hasAdvancedOptions(preset.effect)) {
            writeAdvanced(settings["options"].to<JsonObject>(), preset.effect, expandOptions(config.presetOptions[i]), preset.settings);
        }
    }

    JsonArray favorites = doc["favorites"].to<JsonArray>();
    for (uint8_t i = 0; i < effectCount; ++i) {
        if (config.favorites & (1U << i)) favorites.add(effectIds[i]);
    }
}
}  // namespace gyvertwink
