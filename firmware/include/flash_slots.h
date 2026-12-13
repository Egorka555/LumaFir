#pragma once

#include <Arduino.h>

#include "light_state.h"
#include "pairing.h"

namespace gyvertwink {
constexpr uint32_t effectPresetAddress = 0x308000UL;
constexpr uint32_t effectPresetStride = 0x2000UL;
// Leave room for all 16 effect IDs representable by the favorites mask.
constexpr uint32_t settingsV3Address = effectPresetAddress + 16U * effectPresetStride;
constexpr uint32_t settingsV4Address = settingsV3Address + 0x2000UL;
constexpr uint32_t settingsV5Address = settingsV4Address + 0x2000UL;
constexpr uint32_t spiralPresetsV5Address = settingsV5Address + 0x2000UL;
constexpr uint32_t settingsV6Address = 0x330000UL;
constexpr uint32_t spiralPresetsV6Address = 0x332000UL;
constexpr uint32_t snakePresetsAddress = 0x334000UL;
static_assert(effectPresetAddress + effectCount * effectPresetStride <= settingsV3Address,
              "Preset journals overlap reserved system sectors");

class FlashSlots {
public:
    explicit FlashSlots(uint32_t address) : address_(address) {}

    bool read(uint8_t slot, void* record, size_t size) const {
        return available() && size <= sectorSize &&
               ESP.flashRead(address(slot), static_cast<uint32_t*>(record), size);
    }

    bool blank(uint8_t slot) const {
        uint32_t words[32];
        for (uint32_t offset = 0; offset < sectorSize; offset += sizeof(words)) {
            if (!ESP.flashRead(address(slot) + offset, words, sizeof(words))) return false;
            for (auto word : words) {
                if (word != 0xffffffffUL) return false;
            }
        }
        return true;
    }

    bool write(uint8_t slot, void* record, size_t size) const {
        if (!available() || size > sectorSize) return false;
        uint32_t* words = static_cast<uint32_t*>(record);
        constexpr size_t headerSize = sizeof(uint32_t) * 2;
        return ESP.flashEraseSector(address(slot) / sectorSize) &&
               ESP.flashWrite(address(slot), words, headerSize) &&
               ESP.flashWrite(address(slot) + headerSize, words + 2, size - headerSize);
    }

private:
    static constexpr uint32_t sectorSize = 4096;

    bool available() const {
        // Supported on the verified d1_mini 4 MiB layout only.
        const bool reserved = address_ == 0x300000UL || address_ == 0x302000UL ||
                              address_ == 0x304000UL || address_ == 0x306000UL || address_ == settingsV3Address || address_ == settingsV4Address ||
                              address_ == settingsV5Address || address_ == spiralPresetsV5Address ||
                              address_ == settingsV6Address || address_ == spiralPresetsV6Address || address_ == snakePresetsAddress ||
                              address_ == pairingAddress ||
                              (address_ >= effectPresetAddress &&
                               address_ < effectPresetAddress + effectCount * effectPresetStride &&
                               (address_ - effectPresetAddress) % effectPresetStride == 0);
        return reserved && ESP.getFlashChipRealSize() == 0x400000UL &&
               ESP.getSketchSize() < address_;
    }

    uint32_t address(uint8_t slot) const { return address_ + slot * sectorSize; }
    uint32_t address_;
};
}  // namespace gyvertwink
