#pragma once

#include "playback.h"
#include "advanced_options_json.h"

namespace gyvertwink {
inline bool readCue(JsonObjectConst input, Cue& cue) {
    if (input.isNull() || !readEffect(input["effect"], cue.effect)) return false;
    for (JsonPairConst item : input) {
        const auto key = item.key();
        const auto value = item.value();
        if (key == "effect") continue;
        if (key == "seconds" && value.is<uint16_t>()) {
            cue.seconds = value.as<uint16_t>();
        } else if (key == "favorite" && value.is<bool>()) {
            cue.favorite = value.as<bool>();
        } else if (key == "excluded" && value.is<bool>()) {
            cue.excluded = value.as<bool>();
        } else {
            return false;
        }
    }
    return cue.seconds <= maxHoldSeconds;
}

inline bool readPlaylist(JsonObjectConst input, Playlist& list) {
    if (input.isNull()) return false;
    for (JsonPairConst item : input) {
        const auto key = item.key();
        const auto value = item.value();
        if (key == "seconds" && value.is<uint16_t>()) {
            list.seconds = value.as<uint16_t>();
        } else if (key == "transition_ms" && value.is<uint16_t>()) {
            list.transitionMs = value.as<uint16_t>();
        } else if (key == "shuffle" && value.is<bool>()) {
            list.shuffle = value.as<bool>();
        } else if (key == "favorites_only" && value.is<bool>()) {
            list.favoritesOnly = value.as<bool>();
        } else if (key == "cues" && value.is<JsonArrayConst>()) {
            const JsonArrayConst cues = value.as<JsonArrayConst>();
            if (cues.size() > playlistSteps) return false;
            for (JsonVariantConst cue : cues) {
                if (!readCue(cue.as<JsonObjectConst>(), list.cues[list.count++])) return false;
            }
        } else {
            return false;
        }
    }
    return true;
}

inline bool replacePlaylists(JsonObjectConst input, Preferences& config) {
    if (input.size() != 1) return false;
    const JsonArrayConst lists = input["playlists"].as<JsonArrayConst>();
    if (lists.isNull() || lists.size() > playlistCount) return false;
    static Preferences candidate;
    candidate = config;
    for (auto& list : candidate.playlists) list = Playlist{};
    uint8_t index = 0;
    for (JsonVariantConst list : lists) {
        if (!readPlaylist(list.as<JsonObjectConst>(), candidate.playlists[index++])) return false;
    }
    if (!valid(candidate)) return false;
    config = candidate;
    return true;
}

inline void writePlaylists(JsonDocument& doc, const Preferences& config) {
    JsonArray lists = doc["playlists"].to<JsonArray>();
    for (const auto& list : config.playlists) {
        JsonObject item = lists.add<JsonObject>();
        item["seconds"] = list.seconds;
        item["transition_ms"] = list.transitionMs;
        item["shuffle"] = list.shuffle;
        item["favorites_only"] = list.favoritesOnly;
        JsonArray cues = item["cues"].to<JsonArray>();
        for (uint8_t i = 0; i < list.count; ++i) {
            const Cue& cue = list.cues[i];
            JsonObject entry = cues.add<JsonObject>();
            entry["effect"] = effectId(cue.effect);
            entry["seconds"] = cue.seconds;
            entry["favorite"] = cue.favorite;
            entry["excluded"] = cue.excluded;
        }
    }
}

inline bool patchEffectSettings(JsonObjectConst patch, EffectSettings& settings,
                                Effect effect = Effect::Solid, AdvancedOptions* options = nullptr) {
    if (!patch.size()) return false;
    EffectSettings candidate = settings;
    for (JsonPairConst item : patch) {
        const auto key = item.key();
        const auto value = item.value();
        if (key == "speed" && value.is<uint8_t>() && value.as<uint8_t>() <= 100) {
            candidate.speed = value.as<uint8_t>();
        } else if (key == "scale" && value.is<uint8_t>() &&
                   value.as<uint8_t>() > 0 && value.as<uint8_t>() <= 100) {
            candidate.scale = value.as<uint8_t>();
        } else if (key == "reverse" && value.is<bool>()) {
            candidate.reverse = value.as<bool>();
        } else if (key == "palette" && value.is<uint8_t>() &&
                   value.as<uint8_t>() <= builtinPalettes + customPalettes) {
            candidate.palette = value.as<uint8_t>();
        } else if (key == "options" && options && value.is<JsonObjectConst>()) {
            continue;
        } else {
            return false;
        }
    }
    if (options && !patch["options"].isUnbound() &&
        !readAdvanced(patch["options"].as<JsonObjectConst>(), effect, *options, candidate)) return false;
    settings = candidate;
    return true;
}
}  // namespace gyvertwink
