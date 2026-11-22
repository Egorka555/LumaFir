#include <cassert>
#include <cstdio>
#include <cstring>

#include "advanced_render.h"
#include "effect_presets.h"
#include "settings_journal.h"

using namespace gyvertwink;

struct Flash {
    uint8_t slots[2][4096];
    bool interrupt = false;
    Flash() { memset(slots, 0xff, sizeof slots); }
    bool read(uint8_t slot, void* record, size_t size) {
        memcpy(record, slots[slot], size);
        return true;
    }
    bool blank(uint8_t slot) {
        for (uint8_t byte : slots[slot]) if (byte != 0xff) return false;
        return true;
    }
    bool write(uint8_t slot, void* record, size_t size) {
        memset(slots[slot], 0xff, sizeof slots[slot]);
        memcpy(slots[slot], record, interrupt ? 8 : size);
        return !interrupt;
    }
};

int main(int argc, char** argv) {
    static_assert(static_cast<uint8_t>(Effect::Twinkle) == 5, "Existing IDs must not move");
    static_assert(static_cast<uint8_t>(Effect::Snowfall) == 8, "Snowfall needs the ninth bit");

    Flash oldFlash, newFlash, mapFlash;
    Journal<Preferences044, Flash> oldJournal(oldFlash);
    Preferences044 old{};
    assert(!oldJournal.load(old));
    old.light.on = true;
    old.light.brightness = 176;
    old.light.effect = Effect::Gradient;
    old.settings[2].speed = 73;
    old.settings[2].palette = 4;
    old.settings[2].reverse = true;
    old.active = 1;
    old.paused = true;
    old.playlists[0].count = 1;
    old.playlists[0].cues[0].effect = Effect::Noise;
    old.playlists[0].transitionMs = 350;
    old.schedule.enabled = true;
    strcpy(old.wifiSsid, "synthetic-ssid");
    strcpy(old.wifiPassword, "synthetic-wifi-fixture");
    auto& redWhite = old.palettes[0];
    strcpy(redWhite.name, "Red White");
    redWhite.count = 2;
    redWhite.stops[0] = {0, 255, 0, 0};
    redWhite.stops[1] = {255, 255, 255, 255};
    strcpy(old.presets[0].name, "Noise preset");
    old.presets[0].settings.palette = 4;
    old.presets[0].effect = Effect::Noise;
    old.favorites = 1U << 5;
    assert(oldJournal.save(old));
    old.light.brightness = 177;
    assert(oldJournal.save(old));
    const Flash originalBytes = oldFlash;

    SpatialMap<395> geometry{};
    geometry.ledCount = 395;
    geometry.dimensions = 3;
    for (uint16_t i = 0; i < geometry.ledCount; ++i)
        geometry.points[i] = {uint8_t(i * 31), uint8_t(i * 17), uint8_t(i * 13)};
    Journal<SpatialMap<395>, Flash> mapJournal(mapFlash);
    SpatialMap<395> checkedMap{};
    mapJournal.load(checkedMap);
    assert(mapJournal.save(geometry));
    const Flash originalMap = mapFlash;

    Preferences config;
    Journal<Preferences, Flash, 3> journal(newFlash);
    assert(!journal.load(config) && journal.writable());
    Journal<Preferences044, Flash> readOld(oldFlash);
    Preferences044 previous;
    assert(readOld.load(previous) && previous.light.brightness == 177);
    migrate044(previous, config);
    assert(valid(config) && config.light.on && config.light.brightness == 177);
    assert(config.settings[2].speed == 73 && config.settings[2].reverse && config.settings[2].palette == 4);
    assert(config.settings[6].scale == 30 && config.advanced.ring.count == 1);
    assert(config.active == 1 && config.paused && config.playlists[0].transitionMs == 350);
    assert(config.schedule.enabled && !strcmp(config.wifiSsid,old.wifiSsid) &&
           !strcmp(config.wifiPassword,old.wifiPassword));
    assert(!strcmp(config.palettes[0].name, redWhite.name) && config.palettes[0].stops[1].green == 255);
    assert(config.presets[0].effect == Effect::Noise && config.presets[0].settings.palette == 4);
    assert(config.favorites == old.favorites);
    newFlash.interrupt = true;
    assert(!journal.save(config));
    Journal<Preferences, Flash, 3> afterOutage(newFlash);
    Preferences reloaded;
    assert(!afterOutage.load(reloaded) && afterOutage.writable());
    assert(readOld.load(previous));
    migrate044(previous, reloaded);
    newFlash.interrupt = false;
    assert(afterOutage.save(reloaded));

    JsonDocument patch;
    assert(!deserializeJson(patch, "{\"speed\":62,\"options\":{\"colors\":[16711680,255],\"direction\":2,\"holdSeconds\":30}}"));
    assert(patchEffectSettings(patch.as<JsonObjectConst>(),reloaded.settings[7],Effect::Paint,&reloaded.advanced));
    assert(reloaded.advanced.paint.colors[0].r == 255 && reloaded.advanced.paint.colors[1].b == 255);
    assert(!deserializeJson(patch,"{\"options\":{\"count\":4}}"));
    assert(!patchEffectSettings(patch.as<JsonObjectConst>(),reloaded.settings[6],Effect::Ring,&reloaded.advanced));
    assert(!deserializeJson(patch,"{\"options\":{\"unrecognized\":1}}"));
    assert(!patchEffectSettings(patch.as<JsonObjectConst>(),reloaded.settings[8],Effect::Snowfall,&reloaded.advanced));

    JsonDocument library;
    writeEffectsLibrary(library,reloaded);
    library["favorites"].as<JsonArray>().add("snowfall");
    auto preset = library["presets"][1].to<JsonObject>();
    preset["name"] = "Snow test";
    preset["effect"] = "snowfall";
    auto options = preset["settings"].to<JsonObject>()["options"].to<JsonObject>();
    options["intensity"] = 100;
    options["flake"] = 1;
    options["sway"] = true;
    assert(replaceEffectsLibrary(library.as<JsonObjectConst>(),reloaded));
    assert((reloaded.favorites & 0x100) && reloaded.presetOptions[1].snow.intensity == 100);
    assert(afterOutage.save(reloaded));
    Journal<Preferences, Flash, 3> reboot(newFlash);
    assert(reboot.load(config) && config.favorites == 0x120 && config.advanced.paint.colorCount == 2);
    assert(config.presetOptions[1].snow.flake == gt_three::SnowFlake::MeteorThree);
    JsonDocument savedLibrary;
    writeEffectsLibrary(savedLibrary,config);
    assert(savedLibrary["favorites"][1] == "snowfall");
    assert(savedLibrary["presets"][1]["settings"]["options"]["intensity"] == 100);
    assert(!memcmp(oldFlash.slots,originalBytes.slots,sizeof oldFlash.slots));
    assert(!memcmp(mapFlash.slots,originalMap.slots,sizeof mapFlash.slots));
    assert(mapJournal.load(checkedMap) && checkedMap.points[394].z == geometry.points[394].z);

    Flash snowFlash, ringFlash;
    Journal<EffectPresetBank, Flash> snowJournal(snowFlash), ringJournal(ringFlash);
    EffectPresetBank snowBank{}, ringBank{};
    assert(!snowJournal.load(snowBank) && snowJournal.writable());
    importLegacyPresets(config, Effect::Snowfall, snowBank);
    importLegacyPresets(config, Effect::Ring, ringBank);
    assert(!ringBank.slots[0].value.name[0] && snowBank.slots[0].options.snow.intensity == 100);
    for (uint8_t i = 1; i < effectPresetSlots; ++i) {
        JsonDocument cmd;
        assert(!deserializeJson(cmd, R"({"operation":"save","expected":null,"preset":{"name":"Snow setup","settings":{"options":{"accumulated":16711680,"falling":255}}}})"));
        cmd["slot"] = i;
        const auto object = cmd.as<JsonObjectConst>();
        assert(changeEffectPreset(object, Effect::Snowfall, paletteMask(config), snowBank) == PresetCommand::Ok);
        assert(changeEffectPreset(object, Effect::Snowfall, paletteMask(config), snowBank) == PresetCommand::Conflict);
    }
    assert(snowJournal.save(snowBank));
    assert(!ringJournal.load(ringBank) && ringJournal.writable());
    JsonDocument savedBank;
    writeEffectPresetBank(savedBank, Effect::Snowfall, snowBank);
    JsonDocument command;
    command["slot"] = 9;
    command["operation"] = "rename";
    command["expected"] = savedBank["slots"][9].as<JsonVariantConst>();
    command["name"] = "Renamed";
    assert(changeEffectPreset(command.as<JsonObjectConst>(), Effect::Snowfall, paletteMask(config), snowBank) == PresetCommand::Ok);
    assert(snowJournal.save(snowBank));
    savedBank.clear();
    writeEffectPresetBank(savedBank, Effect::Snowfall, snowBank);
    command.remove("name");
    command["operation"] = "delete";
    command["expected"] = savedBank["slots"][9].as<JsonVariantConst>();
    assert(changeEffectPreset(command.as<JsonObjectConst>(), Effect::Snowfall, paletteMask(config), snowBank) == PresetCommand::Ok);
    snowFlash.interrupt = true;
    assert(!snowJournal.save(snowBank));
    Journal<EffectPresetBank, Flash> afterRestart(snowFlash);
    assert(afterRestart.load(snowBank));
    assert(!strcmp(snowBank.slots[9].value.name, "Renamed"));
    assert(snowBank.slots[9].options.snow.accumulated.r == 255 &&
           snowBank.slots[9].options.snow.accumulated.b == 0 &&
           snowBank.slots[9].options.snow.falling.b == 255);
    assert(readEffectPresetBank(savedBank["slots"].as<JsonArrayConst>(), Effect::Snowfall,
                                paletteMask(config), ringBank));
    assert(!strcmp(ringBank.slots[9].value.name, "Renamed"));
    std::puts("PASS: ten scoped slots, legacy presets, optimistic overwrite, rename/delete, backup and recovery");

    if (argc == 2) {
        auto file = fopen(argv[1], "rb");
        assert(file && fseek(file, 0x4000, SEEK_SET) == 0);
        Flash savedMap, savedConfig;
        assert(fread(savedMap.slots, sizeof savedMap.slots, 1, file) == 1);
        assert(fread(savedConfig.slots, sizeof savedConfig.slots, 1, file) == 1);
        fclose(file);
        Journal<SpatialMap<395>, Flash> archivedMap(savedMap);
        Preferences052 source;
        Journal<Preferences052, Flash, 2> archivedConfig(savedConfig);
        assert(archivedMap.load(checkedMap) && checkedMap.dimensions == 3 && checkedMap.ledCount == 395);
        assert(archivedConfig.load(source));
        migrate052(source, config);
        assert(valid(config) && config.advanced.paint.contrastEncoded == source.advanced.paint.contrastEncoded);
        assert(!memcmp(config.settings,source.settings,sizeof(source.settings)));
        assert(!memcmp(config.palettes,source.palettes,sizeof(source.palettes)));
        assert(!memcmp(config.presetOptions,source.presetOptions,sizeof(source.presetOptions)));
        assert(!memcmp(config.wifiSsid,source.wifiSsid,sizeof(source.wifiSsid)) &&
               !memcmp(config.wifiPassword,source.wifiPassword,sizeof(source.wifiPassword)));
        assert(config.favorites==source.favorites && config.active==source.active);
        assert(config.settings[9].speed==50 && config.advanced.fire.height==65);
        std::puts("PASS: binary schema-2 migration from ESP8266 archive with its 3D map");
    }

    static_assert(static_cast<uint8_t>(Effect::Fire) == 9, "Existing effect IDs must stay unchanged");
    JsonDocument fireCommand;
    assert(!deserializeJson(fireCommand, R"({"slot":9,"operation":"save","expected":null,"preset":{"name":"Blue Flame","settings":{"speed":0,"palette":2,"options":{"height":90,"intensity":56,"flicker":100,"sparks":7}}}})"));
    FirePresetBank fireBank{};
    assert(changeEffectPreset(fireCommand.as<JsonObjectConst>(), Effect::Fire, paletteMask(config), fireBank) == PresetCommand::Ok);
    Flash fireFlash;
    Journal<FirePresetBank, Flash> fireJournal(fireFlash);
    assert(!fireJournal.load(fireBank) && fireJournal.save(fireBank));
    FirePresetBank restoredFire{};
    Journal<FirePresetBank, Flash> fireReboot(fireFlash);
    assert(fireReboot.load(restoredFire));
    JsonDocument fireBackup;
    writeEffectPresetBank(fireBackup, Effect::Fire, restoredFire);
    assert(fireBackup["slots"].size() == 10 && fireBackup["slots"][9]["settings"]["options"]["height"] == 90);
    assert(fireBackup["slots"][9]["settings"]["options"]["intensity"] == 56 &&
           fireBackup["slots"][9]["settings"]["options"]["flicker"] == 100 &&
           fireBackup["slots"][9]["settings"]["palette"] == 2);
    assert(fireBackup["slots"][9]["settings"]["options"]["sparks"] == 7);
    assert(fireBackup["slots"][9]["settings"]["scale"] == 8);
    JsonDocument legacyFire;
    assert(!deserializeJson(legacyFire, R"({"name":"Legacy fire","settings":{"scale":100,"options":{"height":70}}})"));
    FireEffectPreset priorFire;
    assert(readEffectPreset(legacyFire.as<JsonObjectConst>(), Effect::Fire, 15, priorFire));
    JsonDocument backupFire;
    writeEffectPreset(backupFire.as<JsonVariant>(), Effect::Fire, priorFire);
    assert(backupFire["settings"]["options"]["sparks"] == gt_fire::defaultSparks);
    fireCommand["preset"]["settings"]["options"]["sparks"] = 11;
    assert(changeEffectPreset(fireCommand.as<JsonObjectConst>(), Effect::Fire, paletteMask(config), fireBank) == PresetCommand::Conflict);
    fireBank.slots[9] = FireEffectPreset{};
    assert(changeEffectPreset(fireCommand.as<JsonObjectConst>(), Effect::Fire, paletteMask(config), fireBank) == PresetCommand::Invalid);
    std::puts("PASS: Fire tenth preset, backup, reload and option range");

    AdvancedRenderer<395> renderer;
    gt_three::Rgb pixels[395]{};
    for (Effect effect : {Effect::Ring, Effect::Paint, Effect::Snowfall, Effect::Fire}) {
        renderer.reset();
        for (uint32_t now = 0; now < 3300; now += 33)
            assert(renderer.draw(effect,checkedMap,now,config.settings[static_cast<uint8_t>(effect)],config.advanced,pixels));
    }
    std::puts("PASS: 0.4.4 migration, interrupted write, ninth favorite, options and 395-LED renderer");
}
