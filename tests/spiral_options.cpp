#include <cassert>
#include <cstdio>
#include <ArduinoJson.h>
#include "effect_presets.h"

using namespace gyvertwink;

int main() {
    AdvancedOptions source;
    EffectSettings settings;
    settings.speed=75;
    source.spiral.mode=3;
    source.spiral.finish=4;
    source.spiral.turns=8;
    source.spiral.holdSeconds=30;
    source.spiral.first=gt_three::Rgb(255,255,255);
    source.spiral.second=gt_three::Rgb(255,0,0);
    source.spiral.autoColors=true;
    ArduinoJson::JsonDocument document;
    writeAdvanced(document.to<ArduinoJson::JsonObject>(),Effect::Spiral,source,settings);
    assert(document["mode"]==3 && document["finish"]==4);
    assert(document["turns"]==8 && document["holdSeconds"]==30);
    assert(document["first"]==0xffffffUL && document["second"]==0xff0000UL);
    assert(document["colors"].as<ArduinoJson::JsonArray>().size()==4);
    AdvancedOptions decoded;
    EffectSettings updated;
    assert(readAdvanced(document.as<ArduinoJson::JsonObjectConst>(),Effect::Spiral,decoded,updated));
    assert(decoded.spiral.holdSeconds==30);
    assert(decoded.spiral.turns==8 && decoded.spiral.mode==3);
    assert(decoded.spiral.finish==4 && decoded.spiral.autoColors);
    assert(decoded.spiral.first.r==255 && decoded.spiral.second.g==0);
    document["second"]=document["first"];
    assert(!readAdvanced(document.as<ArduinoJson::JsonObjectConst>(),Effect::Spiral,decoded,updated));
    document["second"]=0xff0000UL;

    document["finish"]=5; // invalid, only five modes (0..4)
    assert(!readAdvanced(document.as<ArduinoJson::JsonObjectConst>(),Effect::Spiral,decoded,updated));
    document["finish"]=4;
    document["holdSeconds"]=31;
    assert(!readAdvanced(document.as<ArduinoJson::JsonObjectConst>(),Effect::Spiral,decoded,updated));
    document["holdSeconds"]=30;

    SpiralPresetBank bank;
    ArduinoJson::JsonDocument entry;
    entry["name"]="Holiday dual helix";
    auto opts=entry["settings"].to<ArduinoJson::JsonObject>();
    opts["speed"]=50;
    opts["scale"]=100;
    opts["reverse"]=false;
    opts["palette"]=0;
    opts["options"]=document.as<ArduinoJson::JsonObjectConst>();
    assert(readEffectPreset(entry.as<ArduinoJson::JsonObjectConst>(),Effect::Spiral,0xff,bank.slots[0]));
    ArduinoJson::JsonDocument saved;
    writeEffectPreset(saved.as<ArduinoJson::JsonVariant>(),Effect::Spiral,bank.slots[0]);
    assert(saved["settings"]["options"]["finish"]==4);
    assert(saved["settings"]["options"]["holdSeconds"]==30);

    PreferencesV3 legacy;
    legacy.light.on=true;
    legacy.light.brightness=77;
    legacy.settings[static_cast<uint8_t>(Effect::Fire)].speed=61;
    Preferences next;
    migrateV3(legacy,next);
    assert(next.light.on && next.light.brightness==77);
    assert(next.settings[static_cast<uint8_t>(Effect::Fire)].speed==61);
    assert(next.advanced.spiral.holdSeconds==5);
    assert(next.settings[static_cast<uint8_t>(Effect::Spiral)].speed==50);
    static_assert(sizeof(PreferencesV4) == 1548, "Installed V4 settings layout changed");
    static_assert(sizeof(SpiralPresetBankV4) == 910, "Installed spiral preset layout changed");
    PreferencesV4 v4;
    v4.light.brightness=91;
    v4.advanced.spiral.widthSecond=73;
    v4.advanced.spiral.holdSeconds=23;
    migrateV4(v4,next);
    assert(next.light.brightness==91 && next.advanced.spiral.widthSecond==73);
    assert(next.advanced.spiral.holdSeconds==23 && next.advanced.spiral.explosion.pauseAll);
    SpiralPresetBankV4 oldBank;
    oldBank.slots[0].options.turns=11;
    migrateSpiralPresets(oldBank,bank);
    assert(bank.slots[0].options.turns==11 && bank.slots[0].options.explosion.pauseAll);
    document.clear();
    source.spiral.spacing=23;
    source.spiral.crossing=3;
    source.spiral.contrast=67;
    source.spiral.trailBrightness=44;
    source.spiral.explosion.pauseAll=false;
    writeAdvanced(document.to<ArduinoJson::JsonObject>(),Effect::Spiral,source,settings);
    assert(readAdvanced(document.as<ArduinoJson::JsonObjectConst>(),Effect::Spiral,decoded,updated));
    assert(decoded.spiral.spacing==23 && decoded.spiral.crossing==3);
    assert(decoded.spiral.contrast==67 && decoded.spiral.trailBrightness==44);
    assert(!decoded.spiral.explosion.pauseAll);
    document["autoColors"]=false;
    document["contrast"]=40;
    assert(readAdvanced(document.as<ArduinoJson::JsonObjectConst>(),Effect::Spiral,decoded,updated));
    document["colors"][1]=document["colors"][0];
    assert(!readAdvanced(document.as<ArduinoJson::JsonObjectConst>(),Effect::Spiral,decoded,updated));
    puts("PASS: spiral HA settings, validation, independent presets and V3 migration");
}
