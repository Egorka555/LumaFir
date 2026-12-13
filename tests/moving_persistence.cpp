#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include "advanced_render.h"
#include "effect_presets.h"

using namespace gyvertwink;
struct Flash {
    uint8_t bytes[2][4096];
    bool interrupted = false;
    Flash() { memset(bytes, 255, sizeof(bytes)); }
    bool read(uint8_t slot, void* data, size_t size) { memcpy(data, bytes[slot], size); return true; }
    bool blank(uint8_t slot) { for (uint8_t b : bytes[slot]) if (b != 255) return false; return true; }
    bool write(uint8_t slot, void* data, size_t size) {
        memset(bytes[slot], 255, sizeof(bytes[slot]));
        memcpy(bytes[slot], data, interrupted ? 8 : size);
        return !interrupted;
    }
};

template<typename Bank>
void bankRoundTrip(Effect effect, Flash& flash) {
    Bank bank, restored;
    AdvancedOptions options;
    options.snake.speed = 395;
    options.snake.secondEnabled = true;
    options.spiral.travelSpeedSecond = 137;
    for (auto& slot : bank.slots) {
        strcpy(slot.value.name, "Synthetic preset");
        slot.value.effect = effect;
        slot.apply(options);
    }
    Journal<Bank, Flash, 3> journal(flash);
    assert(!journal.load(restored) && journal.save(bank));
    JsonDocument output;
    writeEffectPresetBank(output, effect, bank);
    assert(readEffectPresetBank(output["slots"], effect, 255, restored));
    JsonDocument second;
    writeEffectPresetBank(second, effect, restored);
    assert(output == second);
    std::string full;
    serializeJson(output, full);
    // Firmware emits one JSON slot at a time. Its content length must match.
    size_t streamed = 12 + effectPresetSlots - 1;
    JsonDocument item;
    for (const auto& slot : bank.slots) {
        item.clear();
        writeEffectPreset(item.to<JsonVariant>(), effect, slot);
        streamed += measureJson(item);
    }
    assert(streamed == full.size());
    printf("%s: ten-slot JSON=%zu bytes, Flash=%zu bytes\n", effectId(effect), full.size(), sizeof(JournalRecord<Bank>));
    flash.interrupted = true;
    bank.slots[9].value.settings.speed = 0;
    assert(!journal.save(bank));
    Journal<Bank, Flash, 3> reboot(flash);
    assert(reboot.load(restored) && restored.slots[9].value.settings.speed == 50);
    flash.interrupted = false;
}

int main(int argc, char** argv) {
    static_assert(uint8_t(Effect::Spiral) == 10 && uint8_t(Effect::Snake) == 11, "Append IDs only");
    static_assert(sizeof(PreferencesV4) == 1548, "Frozen installed V4");
    PreferencesV5 old;
    old.light.on = true;
    old.light.brightness = 73;
    old.light.effect = Effect::Fire;
    old.settings[10].speed = 79;
    old.settings[10].reverse = true;
    old.advanced.spiral.widthSecond = 62;
    old.advanced.spiral.pauseOnCollision = false;
    old.advanced.spiral.spacing = 23;
    old.advanced.fire.height = 87;
    old.playlists[0].count = 1;
    old.playlists[0].cues[0].effect = Effect::Fire;
    old.favorites = 0x600;
    strcpy(old.wifiSsid, "synthetic-network");
    strcpy(old.wifiPassword, "synthetic-test-value");
    old.schedule.enabled = true;
    Preferences next;
    migrateV5(old, next);
    assert(next.light.brightness == 73 && next.advanced.fire.height == 87);
    assert(!memcmp(next.settings, old.settings, sizeof(old.settings)));
    assert(!memcmp(next.playlists, old.playlists, sizeof(old.playlists)));
    assert(!memcmp(next.wifiPassword, old.wifiPassword, sizeof(old.wifiPassword)));
    assert(next.schedule.enabled && next.favorites == old.favorites);
    assert(next.advanced.spiral.travelSpeed == gt_spiral::legacySpeed(79));
    assert(next.advanced.spiral.reverseDirection && next.advanced.spiral.widthSecond == 62);
    assert(!next.advanced.spiral.explosion.pauseAll && next.advanced.spiral.spacing == 23);
    assert(next.advanced.snake.speed == 35);

    Flash settingsFlash, mapFlash, spiralFlash, snakeFlash;
    Journal<Preferences, Flash, 6> settings(settingsFlash);
    SpatialMap<395> map{};
    map.ledCount = 395; map.dimensions = 3;
    for (uint16_t i = 0; i < 395; ++i) {
        map.points[i] = {uint8_t(i*71), uint8_t(i*251), uint8_t(i*37)};
    }
    Journal<SpatialMap<395>, Flash> maps(mapFlash);
    assert(!settings.load(next) && settings.save(next));
    assert(!maps.load(map) && maps.save(map));
    bankRoundTrip<SpiralPresetBank>(Effect::Spiral, spiralFlash);
    bankRoundTrip<SnakePresetBank>(Effect::Snake, snakeFlash);
    PresetTransfer transfer;
    SpiralPresetBank staged, current;
    transfer.begin(Effect::Spiral, current, 19, 100);
    JsonDocument entry;
    strcpy(staged.slots[0].value.name, "Uploaded");
    writeEffectPreset(entry.to<JsonVariant>(), Effect::Spiral, staged.slots[0]);
    assert(!transfer.stage<SpiralPresetBank>(Effect::Snake, 19, 101, 0, entry.as<JsonVariantConst>(), 255));
    assert(!transfer.stage<SpiralPresetBank>(Effect::Spiral, 20, 101, 0, entry.as<JsonVariantConst>(), 255));
    assert(transfer.stage<SpiralPresetBank>(Effect::Spiral, 19, 101, 0, entry.as<JsonVariantConst>(), 255));
    assert(transfer.finish(Effect::Spiral, 19, 102, current, 255) == PresetCommand::Invalid);
    JsonDocument empty;
    for (uint8_t i = 1; i < 10; ++i)
        assert(transfer.stage<SpiralPresetBank>(Effect::Spiral, 19, 103, i, empty.as<JsonVariantConst>(), 255));
    auto concurrent = current;
    concurrent.slots[0].value.settings.speed = 3;
    assert(transfer.finish(Effect::Spiral, 19, 104, concurrent, 255) == PresetCommand::Conflict);
    assert(transfer.finish(Effect::Spiral, 19, 104, current, 255) == PresetCommand::Ok);
    assert(!strcmp(current.slots[0].value.name, "Uploaded"));
    assert(transfer.finish(Effect::Spiral, 19, 105, current, 255) == PresetCommand::Invalid);
    transfer.begin(Effect::Spiral, current, 21, 1000);
    assert(!transfer.stage<SpiralPresetBank>(Effect::Spiral, 21, 31000, 0, entry.as<JsonVariantConst>(), 255));
    // Different payloads reuse the same scratch buffer; all records remain intact.
    Preferences reloaded;
    SpatialMap<395> mapCopy;
    assert(maps.load(mapCopy) && settings.load(reloaded));
    assert(!memcmp(map.points, mapCopy.points, sizeof(map.points)));
    assert(reloaded.advanced.spiral.widthSecond == 62 && reloaded.advanced.fire.height == 87);

    for (auto effect : {Effect::Snake, Effect::Spiral}) {
        JsonDocument output;
        writeAdvanced(output.to<JsonObject>(), effect, next.advanced, next.settings[uint8_t(effect)]);
        AdvancedOptions decoded;
        EffectSettings common;
        assert(readAdvanced(output.as<JsonObjectConst>(), effect, decoded, common));
        JsonDocument again;
        writeAdvanced(again.to<JsonObject>(), effect, decoded, common);
        assert(output == again);
        output["boomSparks"] = 41;
        assert(!readAdvanced(output.as<JsonObjectConst>(), effect, decoded, common));
        output["boomSparks"] = 40;
        output["randomMask"] = 0;
        assert(!readAdvanced(output.as<JsonObjectConst>(), effect, decoded, common));
    }
    if (argc == 2) {
        JsonDocument fixture;
        AdvancedOptions defaults;
        EffectSettings settings;
        writeAdvanced(fixture["snake"].to<JsonObject>(), Effect::Snake, defaults, settings);
        writeAdvanced(fixture["spiral"].to<JsonObject>(), Effect::Spiral, defaults, settings);
        std::string json;
        serializeJson(fixture, json);
        FILE* file = fopen(argv[1], "wb");
        assert(file && fwrite(json.data(), 1, json.size(), file) == json.size());
        fclose(file);
    }

    AdvancedRenderer<395> renderer, preview;
    gt_three::Rgb pixels[395], copy[395];
    EffectSettings common;
    for (unsigned round = 0; round < 5; ++round) {
        for (auto effect : {Effect::Fire, Effect::Snowfall, Effect::Spiral, Effect::Snake, Effect::Paint, Effect::Ring}) {
            assert(renderer.draw(effect, map, round*1000, common, next.advanced, pixels));
            preview = renderer;
            assert(renderer.draw(effect, map, round*1000+33, common, next.advanced, pixels));
            assert(preview.draw(effect, map, round*1000+33, common, next.advanced, copy));
            assert(!memcmp(pixels, copy, sizeof(pixels)));
        }
    }
    puts("PASS: V5 migration, complete option round trips, ten presets, interrupted writes, interleaved journals, renderer switching and preview copy");
}
