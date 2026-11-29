#pragma once

#include "effects_library_json.h"
#include "settings_journal.h"

namespace gyvertwink {
constexpr uint8_t effectPresetSlots = 10;

struct EffectPreset {
    Preset value;
    AdvancedOptions052 options;
    AdvancedOptions expanded() const { return expandOptions(options); }
    void apply(const AdvancedOptions& source) { options = legacyOptions(source); }
};

struct FireEffectPreset {
    Preset value;
    gt_fire::Options options;
    AdvancedOptions expanded() const {
        AdvancedOptions expanded;
        expanded.fire = options;
        return expanded;
    }
    void apply(const AdvancedOptions& source) { options = source.fire; }
};

struct SpiralEffectPresetV4 {
    Preset value;
    gt_spiral::OptionsV4 options;
};
struct SpiralEffectPreset {
    Preset value;
    gt_spiral::Options options;
    AdvancedOptions expanded() const {
        AdvancedOptions expanded;
        expanded.spiral = options;
        return expanded;
    }
    void apply(const AdvancedOptions& source) { options = source.spiral; }
};

template<typename Slot>
struct PresetBankFor {
    using Entry = Slot;
    Entry slots[effectPresetSlots];
};
using EffectPresetBank = PresetBankFor<EffectPreset>;
using FirePresetBank = PresetBankFor<FireEffectPreset>;
using SpiralPresetBank = PresetBankFor<SpiralEffectPreset>;
using SpiralPresetBankV4 = PresetBankFor<SpiralEffectPresetV4>;

inline void migrateSpiralPresets(const SpiralPresetBankV4& source, SpiralPresetBank& target) {
    for (uint8_t i = 0; i < effectPresetSlots; ++i) {
        target.slots[i].value = source.slots[i].value;
        gt_spiral::migrateOptionsV4(source.slots[i].options, target.slots[i].options);
    }
}
static_assert(sizeof(JournalRecord<EffectPresetBank>) == 996, "Existing preset banks must retain their layout");
static_assert(sizeof(JournalRecord<FirePresetBank>) <= 4096, "Fire preset bank exceeds Flash sector");
static_assert(sizeof(JournalRecord<SpiralPresetBank>) <= 4096, "Spiral preset bank exceeds Flash sector");

inline void importLegacyPresets(const Preferences& config, Effect effect, EffectPresetBank& bank) {
    uint8_t destination = 0;
    for (uint8_t i = 0; i < presetCount; ++i) {
        if (config.presets[i].name[0] && config.presets[i].effect == effect) {
            bank.slots[destination].value = config.presets[i];
            bank.slots[destination++].options = config.presetOptions[i];
        }
    }
}

// Fire has no slots in the old shared library.
inline void importLegacyPresets(const Preferences&, Effect, FirePresetBank&) {}
inline void importLegacyPresets(const Preferences&, Effect, SpiralPresetBank&) {}

inline uint8_t paletteMask(const Preferences& config) {
    uint8_t mask = 0;
    for (uint8_t i = 0; i <= builtinPalettes + customPalettes; ++i) {
        if (validPaletteId(config, i)) mask |= 1U << i;
    }
    return mask;
}

template<typename Slot>
bool readEffectPreset(JsonObjectConst input, Effect effect, uint8_t palettes, Slot& slot) {
    slot = Slot{};
    slot.value.effect = effect;
    AdvancedOptions options;
    if (input.size() != 2 || !readName(input["name"], slot.value.name) ||
        !patchEffectSettings(input["settings"].as<JsonObjectConst>(), slot.value.settings, effect, &options) ||
        slot.value.settings.palette >= 8 || !(palettes & (1U << slot.value.settings.palette))) return false;
    slot.apply(options);
    return true;
}

template<typename Bank>
bool readEffectPresetBank(JsonArrayConst input, Effect effect, uint8_t palettes, Bank& bank) {
    if (input.size() != effectPresetSlots) return false;
    uint8_t index = 0;
    for (const auto item : input) {
        auto& slot = bank.slots[index++];
        if (item.isNull()) slot = typename Bank::Entry{};
        else if (!readEffectPreset(item.as<JsonObjectConst>(), effect, palettes, slot)) return false;
    }
    return true;
}

template<typename Slot>
void writeEffectPreset(JsonVariant output, Effect effect, const Slot& slot) {
    auto item = output.to<JsonObject>();
    item["name"] = slot.value.name;
    auto settings = item["settings"].to<JsonObject>();
    writeSettings(settings, slot.value.settings);
    if (hasAdvancedOptions(effect)) {
        writeAdvanced(settings["options"].to<JsonObject>(), effect, slot.expanded(), slot.value.settings);
    }
}

template<typename Bank>
void writeEffectPresetBank(JsonDocument& doc, Effect effect, const Bank& bank) {
    auto items = doc["slots"].to<JsonArray>();
    for (const auto& slot : bank.slots) {
        if (slot.value.name[0]) writeEffectPreset(items.add<JsonVariant>(), effect, slot);
        else items.add(nullptr);
    }
}

enum class PresetCommand { Ok, Invalid, Conflict };

template<typename Bank>
PresetCommand changeEffectPreset(JsonObjectConst input, Effect effect, uint8_t palettes, Bank& bank) {
    const auto index = input["slot"];
    if (!index.is<uint8_t>() || index.as<uint8_t>() >= effectPresetSlots || input["expected"].isUnbound()) {
        return PresetCommand::Invalid;
    }
    auto& slot = bank.slots[index.as<uint8_t>()];
    JsonDocument current;
    if (slot.value.name[0]) writeEffectPreset(current.as<JsonVariant>(), effect, slot);
    if (current.as<JsonVariantConst>() != input["expected"]) return PresetCommand::Conflict;
    const auto operation = input["operation"] | "";
    if (!strcmp(operation,"save") && input.size()==4) {
        typename Bank::Entry candidate;
        if (!readEffectPreset(input["preset"].as<JsonObjectConst>(), effect, palettes, candidate)) {
            return PresetCommand::Invalid;
        }
        slot = candidate;
        return PresetCommand::Ok;
    }
    if (!strcmp(operation,"rename") && input.size()==4 && slot.value.name[0] &&
        readName(input["name"], slot.value.name)) return PresetCommand::Ok;
    if (!strcmp(operation,"delete") && input.size()==3 && slot.value.name[0]) {
        slot = typename Bank::Entry{};
        return PresetCommand::Ok;
    }
    return PresetCommand::Invalid;
}
}
