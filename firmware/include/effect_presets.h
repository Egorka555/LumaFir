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
struct SpiralEffectPresetV5 {
    Preset value;
    gt_spiral::OptionsV5 options;
};
struct SnakeEffectPreset {
    Preset value;
    gt_snake::Options options;
    AdvancedOptions expanded() const {
        AdvancedOptions expanded;
        expanded.snake = options;
        return expanded;
    }
    void apply(const AdvancedOptions& source) { options = source.snake; }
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
using SpiralPresetBankV5 = PresetBankFor<SpiralEffectPresetV5>;
using SnakePresetBank = PresetBankFor<SnakeEffectPreset>;

inline void migrateSpiralPresets(const SpiralPresetBankV4& source, SpiralPresetBank& target) {
    for (uint8_t i = 0; i < effectPresetSlots; ++i) {
        target.slots[i].value = source.slots[i].value;
        gt_spiral::migrateOptionsV4(source.slots[i].options, target.slots[i].options);
        target.slots[i].options.travelSpeed = gt_spiral::legacySpeed(source.slots[i].value.settings.speed);
        target.slots[i].options.reverseDirection = source.slots[i].value.settings.reverse;
    }
}
inline void migrateSpiralPresets(const SpiralPresetBankV5& source, SpiralPresetBank& target) {
    for (uint8_t i = 0; i < effectPresetSlots; ++i) {
        target.slots[i].value = source.slots[i].value;
        gt_spiral::migrateOptionsV5(source.slots[i].options, target.slots[i].options);
        target.slots[i].options.travelSpeed = gt_spiral::legacySpeed(source.slots[i].value.settings.speed);
        target.slots[i].options.reverseDirection = source.slots[i].value.settings.reverse;
    }
}
static_assert(sizeof(JournalRecord<SnakePresetBank>) <= 4096, "Snake preset bank exceeds Flash sector");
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
inline void importLegacyPresets(const Preferences&, Effect, SnakePresetBank&) {}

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

// One bounded RAM transaction for the synchronous API. Ten small uploads are
// validated before a single journal commit; interruption leaves Flash intact.
class PresetTransfer {
    alignas(16) uint8_t bytes_[sizeof(SpiralPresetBank)];
    uint32_t token_ = 0, touched_ = 0, originalCrc_ = 0;
    uint16_t received_ = 0;
    Effect effect_ = Effect::Solid;
    bool matches(Effect effect, uint32_t token, uint32_t now) const {
        return token_ && token == token_ && effect == effect_ && now-touched_ < 30000U;
    }
public:
    template<typename Bank>
    void begin(Effect effect, const Bank& source, uint32_t token, uint32_t now) {
        static_assert(sizeof(Bank) <= sizeof(bytes_), "Preset transfer exceeds bounded storage");
        static_assert(sizeof(Bank) == sizeof(typename Bank::Entry)*effectPresetSlots, "Unexpected preset layout");
        memcpy(bytes_, &source, sizeof(source));
        originalCrc_ = checksum(reinterpret_cast<const uint8_t*>(&source), sizeof(source));
        effect_ = effect; token_ = token; touched_ = now; received_ = 0;
    }
    template<typename Bank>
    bool stage(Effect effect, uint32_t token, uint32_t now, uint8_t index, JsonVariantConst input, uint8_t palettes) {
        if (!matches(effect, token, now) || index >= effectPresetSlots || input.isUnbound()) return false;
        typename Bank::Entry candidate;
        if (!input.isNull() && !readEffectPreset(input.as<JsonObjectConst>(), effect, palettes, candidate)) return false;
        memcpy(bytes_ + index*sizeof(candidate), &candidate, sizeof(candidate));
        received_ |= 1U << index; touched_ = now;
        return true;
    }
    template<typename Bank>
    PresetCommand finish(Effect effect, uint32_t token, uint32_t now, Bank& current, uint8_t palettes) {
        if (!matches(effect, token, now) || received_ != 0x3ffU) return PresetCommand::Invalid;
        if (originalCrc_ != checksum(reinterpret_cast<const uint8_t*>(&current), sizeof(current))) return PresetCommand::Conflict;
        for (uint8_t i = 0; i < effectPresetSlots; ++i) {
            typename Bank::Entry slot;
            memcpy(static_cast<void*>(&slot), bytes_ + i*sizeof(slot), sizeof(slot));
            if (slot.value.name[0] && (slot.value.settings.palette >= 8 ||
                !(palettes & (1U << slot.value.settings.palette)))) return PresetCommand::Invalid;
        }
        memcpy(static_cast<void*>(&current), bytes_, sizeof(current)); token_ = 0;
        return PresetCommand::Ok;
    }
};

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
