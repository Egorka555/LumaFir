#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <new>

namespace gyvertwink {
inline void* journalScratch() {
    // Foreground journal operations are synchronous and never nest. Reuse one
    // Flash-sector buffer instead of retaining one scratch record per payload.
    alignas(16) static uint8_t buffer[4096];
    return buffer;
}
enum class SlotState { Empty, Valid, Incomplete, Foreign };

inline uint32_t checksum(const uint8_t* bytes, size_t size) {
    uint32_t crc = 0xffffffffUL;
    for (size_t i = 0; i < size; ++i) {
        crc ^= bytes[i];
        for (uint8_t bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ (0xedb88320UL & (0UL - (crc & 1)));
        }
    }
    return ~crc;
}

template <typename Payload>
struct JournalRecord {
    uint32_t magic;
    uint32_t schema;
    uint32_t sequence;
    Payload payload;
    uint32_t crc;
};

template <typename Payload, typename Device, uint32_t Schema = 1>
class Journal {
    using Record = JournalRecord<Payload>;
    static constexpr uint32_t magic = 0x47544346UL;
    static constexpr uint32_t schema = Schema;
    static_assert(sizeof(Record) % 4 == 0, "Flash writes require alignment");

public:
    explicit Journal(Device& device) : device_(device) {}

    bool load(Payload& payload) { return load(payload, scratch()); }

    bool load(Payload& payload, Record& record) {
        bool found = false;
        writable_ = true;
        for (uint8_t slot = 0; slot < 2; ++slot) {
            const auto state = inspect(slot, record);
            if (state == SlotState::Foreign) writable_ = false;
            if (state != SlotState::Valid) continue;
            if (!found || static_cast<int32_t>(record.sequence - sequence_) > 0) {
                current_ = slot;
                sequence_ = record.sequence;
                payload = record.payload;
                found = true;
            }
        }
        return found;
    }

    bool save(const Payload& payload) {
        if (!writable_) return false;
        const uint8_t slot = current_ ^ 1;
        auto& record = scratch();
        memset(static_cast<void*>(&record), 0, sizeof(record));
        record.magic = magic;
        record.schema = schema;
        record.sequence = sequence_ + 1;
        record.payload = payload;
        record.crc = recordChecksum(record);
        if (!device_.write(slot, &record, sizeof(record))) return false;
        const uint32_t expectedCrc = record.crc;
        const uint32_t expectedSequence = record.sequence;
        if (inspect(slot, record) != SlotState::Valid || record.sequence != expectedSequence ||
            record.crc != expectedCrc) return false;
        sequence_ = expectedSequence;
        current_ = slot;
        return true;
    }

    bool writable() const { return writable_; }

private:
    // Each journal operation runs synchronously. Large Flash records stay off the ESP stack.
    static Record& scratch() {
        static_assert(sizeof(Record) <= 4096, "Journal record exceeds the shared Flash-sector buffer");
        static_assert(alignof(Record) <= 16, "Unsupported journal payload alignment");
        return *new (journalScratch()) Record;
    }

    static uint32_t recordChecksum(const Record& record) {
        return checksum(reinterpret_cast<const uint8_t*>(&record), offsetof(Record, crc));
    }

    SlotState inspect(uint8_t slot, Record& record) {
        if (!device_.read(slot, &record, sizeof(record))) return SlotState::Foreign;
        if (record.magic == 0xffffffffUL) {
            return device_.blank(slot) ? SlotState::Empty : SlotState::Foreign;
        }
        if (record.magic == magic && record.schema == 0xffffffffUL) {
            return SlotState::Incomplete;
        }
        if (record.magic != magic || record.schema != schema) return SlotState::Foreign;
        return record.crc == recordChecksum(record) ? SlotState::Valid : SlotState::Incomplete;
    }

    Device& device_;
    uint32_t sequence_ = 0;
    uint8_t current_ = 1;
    bool writable_ = false;
};
}  // namespace gyvertwink
