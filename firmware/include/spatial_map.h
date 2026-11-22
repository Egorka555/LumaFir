#pragma once

#include <ArduinoJson.h>
#include <stdint.h>

namespace gyvertwink {
struct Coordinates {
    uint8_t x;
    uint8_t y;
    uint8_t z;
};

template <uint16_t Count>
struct SpatialMap {
    Coordinates points[Count];
    uint16_t ledCount;
    uint8_t dimensions;

    bool valid() const { return ledCount == Count && (dimensions == 2 || dimensions == 3); }
};

inline uint8_t hexDigit(char input) {
    if (input >= '0' && input <= '9') return input - '0';
    if (input >= 'a' && input <= 'f') return input - 'a' + 10;
    if (input >= 'A' && input <= 'F') return input - 'A' + 10;
    return 255;
}

template <uint16_t Count>
bool readSpatialMap(JsonObjectConst input, SpatialMap<Count>& output) {
    if (input.size() != 2 || !input["dimensions"].is<uint8_t>()) return false;
    const auto dimensions = input["dimensions"].as<uint8_t>();
    const auto packed = input["points"].as<JsonString>();
    if ((dimensions != 2 && dimensions != 3) || packed.size() != Count * dimensions * 2) {
        return false;
    }
    for (size_t i = 0; i < packed.size(); ++i) {
        if (hexDigit(packed.c_str()[i]) == 255) return false;
    }
    const char* cursor = packed.c_str();
    auto next = [&cursor]() {
        const uint8_t value = hexDigit(cursor[0]) * 16 + hexDigit(cursor[1]);
        cursor += 2;
        return value;
    };
    for (auto& point : output.points) {
        point.x = next();
        point.y = next();
        point.z = dimensions == 3 ? next() : 0;
    }
    output.ledCount = Count;
    output.dimensions = dimensions;
    return true;
}
}  // namespace gyvertwink
