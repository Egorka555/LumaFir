#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "light_state.h"

using namespace gyvertwink;

bool update(const char* json, LightState& state) {
    ArduinoJson::JsonDocument doc;
    return !ArduinoJson::deserializeJson(doc, json) &&
           applyPatch(doc.as<ArduinoJson::JsonObjectConst>(), state);
}

int main() {
    LightState state;
    assert(!state.on && state.brightness == 128 && state.effect == Effect::Solid);
    assert(update(R"({"on":true,"brightness":99,"effect":"rainbow"})", state));
    assert(state.on && state.brightness == 99 && state.effect == Effect::Rainbow);
    for (const char* invalid : {"{}", "[]", "{", R"({"on":1})", R"({"on":"false"})",
                                R"({"on":false,"brightness":0})",
                                R"({"brightness":true})", R"({"brightness":-1})",
                                R"({"brightness":256})", R"({"brightness":10.0})",
                                R"({"effect":"unknown"})", R"({"extra":1})"}) {
        assert(!update(invalid, state));
        assert(state.on && state.brightness == 99 && state.effect == Effect::Rainbow);
    }
    assert(update(R"({"on":false})", state));
    assert(!state.on && state.brightness == 99 && state.effect == Effect::Rainbow);
    assert(update(R"({"effect":"solid","brightness":255})", state));
    assert(!state.on && state.brightness == 255 && strcmp(effectId(state.effect), "solid") == 0);
    assert(outputLevel(1, 16) == 1 && outputLevel(255, 16) == 16);
    puts("PASS: firmware state validation, atomic updates, effects and brightness limit");
}
