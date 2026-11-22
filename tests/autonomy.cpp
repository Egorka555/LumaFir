#include <assert.h>
#include <stdio.h>

#include "calibration_session.h"
#include "effects_library_json.h"
#include "playback_json.h"
#include "settings_journal.h"
#include "spatial_map.h"

using namespace gyvertwink;

static_assert(advancePhase(0, 30, 100) == 12000, "Maximum speed matches the stock gradient");
static_assert(advancePhase(23000, 1000, 0) == 23000, "Zero speed stops the animation");
static_assert(advancePhase(65535000, 5, 100) == 1000, "The clock wraps at 65536 steps");
static_assert(advancePhase(12000, 30, 100, true) == 0, "Reverse undoes a forward phase step");
static_assert(advancePhase(1000, 5, 100, true) == 65535000, "Reverse wraps through zero");
static_assert(advancePhase(54321, 0, 100, true) == 54321, "Changing direction leaves the current phase intact");
static_assert(!useRightStop(0, 255, 127) && useRightStop(0, 255, 128), "Both endpoint colors occupy half the palette");
static_assert(!useRightStop(40, 200, 119) && useRightStop(40, 200, 120), "Hard edges follow the stop spacing");
static_assert(diagonalPalettePosition(12, 244, false) == 0 &&
              diagonalPalettePosition(12, 12, true) == 0, "The leading edge travels in opposite directions");
static_assert(diagonalPalettePosition(12, 40, false) == 52 &&
              diagonalPalettePosition(24, 40, false) == 64 &&
              diagonalPalettePosition(12, 40, true) == 228 &&
              diagonalPalettePosition(24, 40, true) == 240, "Both directions advance through palette colors equally");

struct SimulatedFlash {
    uint8_t slots[2][4096];
    bool interrupt = false;

    SimulatedFlash() { memset(slots, 0xff, sizeof(slots)); }

    bool read(uint8_t slot, void* record, size_t size) {
        memcpy(record, slots[slot], size);
        return true;
    }

    bool blank(uint8_t slot) {
        for (uint8_t byte : slots[slot]) {
            if (byte != 0xff) return false;
        }
        return true;
    }

    bool write(uint8_t slot, void* record, size_t size) {
        memset(slots[slot], 0xff, sizeof(slots[slot]));
        memcpy(slots[slot], record, interrupt ? 8 : size);
        return !interrupt;
    }
};

int main() {
    Preferences config;
    JsonDocument input;
    assert(!deserializeJson(input, R"({"playlists":[{"seconds":10,"cues":[
        {"effect":"solid","favorite":true},{"effect":"solid","excluded":true},
        {"effect":"rainbow","seconds":5,"favorite":true}
    ]}]})"));
    assert(replacePlaylists(input.as<JsonObjectConst>(), config));
    config.light.on = true;
    config.active = 1;
    assert(valid(config));

    Playback player;
    const uint32_t start = 0xffffff00UL;
    player.reset(config, start);
    assert(player.effect(config) == Effect::Solid);
    assert(!player.tick(config, start + 9999UL, 0));
    assert(player.tick(config, start + 10000UL, 0));
    assert(player.index() == 2 && player.effect(config) == Effect::Rainbow);
    player.startPreview(Effect::Solid, start + 12000UL, 3000);
    assert(player.previewing() && player.effect(config) == Effect::Solid);
    assert(!player.tick(config, start + 14999UL, 0));
    assert(player.tick(config, start + 15000UL, 0));
    assert(!player.previewing() && player.effect(config) == Effect::Rainbow);
    assert(!player.tick(config, start + 17999UL, 0));
    assert(player.tick(config, start + 18000UL, 0));
    assert(player.effect(config) == Effect::Solid);

    config.playlists[0].shuffle = true;
    assert(player.step(config, 20000, 1, 9));
    assert(player.effect(config) == Effect::Rainbow);
    config.paused = true;
    assert(!player.tick(config, 40000, 0));
    assert(player.step(config, 40000, -1, 0));
    assert(player.effect(config) == Effect::Solid);

    assert(!deserializeJson(input, R"({"playlists":[{"cues":[{"effect":"rainbow","excluded":true}]}]})"));
    assert(!replacePlaylists(input.as<JsonObjectConst>(), config));
    assert(config.playlists[0].count == 3);
    puts("PASS: autonomous timing, exclusion, shuffle, pause, preview and invalid update");

    SimulatedFlash flash;
    Journal<Preferences, SimulatedFlash> journal(flash);
    Preferences saved;
    assert(!journal.load(saved));
    assert(journal.writable());
    assert(journal.save(config));
    config.light.brightness = 42;
    flash.interrupt = true;
    assert(!journal.save(config));

    Journal<Preferences, SimulatedFlash> afterReset(flash);
    assert(afterReset.load(saved));
    assert(saved.light.brightness == 128 && saved.active == 1 && saved.light.on);
    assert(afterReset.writable());
    flash.interrupt = false;
    assert(afterReset.save(config));

    Journal<Preferences, SimulatedFlash> afterSave(flash);
    assert(afterSave.load(saved));
    assert(saved.light.brightness == 42);
    flash.slots[0][3] = 0xaa;
    Journal<Preferences, SimulatedFlash> foreignSlot(flash);
    assert(foreignSlot.load(saved));
    assert(!foreignSlot.writable() && !foreignSlot.save(config));
    puts("PASS: interrupted Flash update, recovered state and protection of foreign data");

    ScheduleClock clock;
    Schedule schedule;
    schedule.enabled = true;
    schedule.count = 1;
    schedule.events[0].minute = 7 * 60;
    schedule.events[0].days = 1;
    schedule.events[0].on = true;
    tm local{};
    local.tm_wday = 1;
    local.tm_year = 126;
    local.tm_yday = 12;
    local.tm_hour = 7;
    bool power = false;
    assert(valid(schedule));
    assert(!clock.poll(schedule, 0, local, power));
    local.tm_min = 59;
    local.tm_hour = 6;
    assert(!clock.poll(schedule, validClockAfter, local, power));
    local.tm_min = 0;
    local.tm_hour = 7;
    assert(clock.poll(schedule, validClockAfter + 60, local, power) && power);
    power = false;  // A manual change holds through duplicate polls and a repeated local hour.
    assert(!clock.poll(schedule, validClockAfter + 61, local, power));
    assert(!clock.poll(schedule, validClockAfter + 3660, local, power) && !power);
    schedule.events[1] = schedule.events[0];
    schedule.count = 2;
    assert(!valid(schedule));
    puts("PASS: weekly scheduling, invalid clock, manual override and repeated local hour");

    CalibrationSession calibration;
    assert(calibration.start(123, start));
    assert(!calibration.start(456, start));
    assert(!calibration.select(456, 0, 395, start));
    assert(!calibration.select(123, 395, 395, start));
    assert(calibration.select(123, 394, 395, start + 11000UL));
    assert(calibration.select(123, -1, 395, start + 21000UL));
    assert(calibration.expired(start + 33000UL));
    calibration.finish();
    assert(!calibration.active());
    puts("PASS: calibration lease, wrap-around, LED bounds and ownership");

    LegacyPreferences legacy{};
    legacy.light.brightness = 67;
    legacy.settings[1].scale = 44;
    Preferences migrated;
    migrate(legacy, migrated);
    assert(migrated.light.brightness == 67 && migrated.settings[1].scale == 44);
    assert(migrated.settings[2].scale == 100 && migrated.settings[1].palette == 0);
    puts("PASS: legacy payload retains light and effect settings");

    Preferences effects;
    assert(!deserializeJson(input, R"({
        "palettes":[{"name":"Test","stepped":true,"stops":[
            {"position":0,"rgb":16711680},{"position":255,"rgb":255}
        ]}],
        "presets":[{"name":"Cloud","effect":"noise","settings":{"palette":4,"speed":30}}],
        "favorites":["twinkle","noise"]
    })"));
    assert(replaceEffectsLibrary(input.as<JsonObjectConst>(), effects));
    assert(effects.palettes[0].stops[0].red == 255);
    assert(effects.presets[0].effect == Effect::Noise && effects.presets[0].settings.palette == 4);
    assert(!deserializeJson(input, R"({"palettes":[],"presets":[{"name":"Invalid","effect":"noise","settings":{"palette":4}}],"favorites":[]})"));
    assert(!replaceEffectsLibrary(input.as<JsonObjectConst>(), effects));
    assert(effects.palettes[0].count == 2);
    JsonDocument exported;
    writeEffectsLibrary(exported, effects);
    Preferences restoredEffects;
    assert(replaceEffectsLibrary(exported.as<JsonObjectConst>(), restoredEffects));
    assert(restoredEffects.favorites == effects.favorites);

    SpatialMap<2> geometry{};
    assert(!deserializeJson(input, R"({"dimensions":3,"points":"ff0030aabbcc"})"));
    assert(readSpatialMap(input.as<JsonObjectConst>(), geometry));
    assert(geometry.valid() && geometry.points[1].z == 204);
    assert(!deserializeJson(input, R"({"dimensions":3,"points":"ff0030aabbcg"})"));
    assert(!readSpatialMap(input.as<JsonObjectConst>(), geometry) && geometry.points[1].z == 204);
    puts("PASS: effect library round trip, palette references, and transactional packed map");
}
