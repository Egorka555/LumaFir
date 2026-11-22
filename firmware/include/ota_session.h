#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace gyvertwink {
constexpr char otaProfile[] = "gyvertwink-d1mini-4m-395-rgb-gpio5";
constexpr uint32_t otaMaxImage = 0x100000;
constexpr uint32_t otaAppHeader = 0x1000;
constexpr size_t otaChunkSize = 1024;
constexpr uint32_t otaTimeoutMs = 30000;

enum class OtaResult { Ok, Invalid, Busy, Offset, Image, Hash, Flash };

inline uint8_t otaHex(char c) {
    if (c >= '0' && c <= '9') return c-'0';
    if (c >= 'a' && c <= 'f') return c-'a'+10;
    if (c >= 'A' && c <= 'F') return c-'A'+10;
    return 255;
}

inline bool otaDecode(const char* input, size_t size, uint8_t* output) {
    for (size_t i = 0; i < size; ++i) {
        const uint8_t hi=otaHex(input[2*i]), lo=otaHex(input[2*i+1]);
        if (hi > 15 || lo > 15) return false;
        output[i]=(hi<<4)|lo;
    }
    return true;
}

template<typename Storage, typename Sha256>
class OtaSession {
public:
    bool active() const { return size_ != 0; }
    bool restarting() const { return restarting_; }
    uint32_t offset() const { return offset_; }
    uint32_t size() const { return size_; }

    OtaResult begin(uint32_t size, const char* digest, size_t digestLength, uint32_t now) {
        if (active() || restarting()) return OtaResult::Busy;
        if (size <= otaAppHeader+4 || size > otaMaxImage || size%4 ||
            digestLength != 64 || !otaDecode(digest, sizeof(expected_), expected_)) return OtaResult::Invalid;
        if (!storage_.begin(size)) return OtaResult::Flash;
        sha_.begin();
        size_=size;
        offset_=0;
        touched_=now;
        return OtaResult::Ok;
    }

    OtaResult append(uint32_t offset, const char* hex, size_t length, uint32_t now) {
        if (!active() || restarting()) return OtaResult::Busy;
        if (offset != offset_ || offset == size_) return OtaResult::Offset;
        const auto count=length/2;
        // The fixed block size also guarantees both image headers are
        // entirely inside a block, including during a retry.
        const size_t expected=size_-offset_ > otaChunkSize ? otaChunkSize : size_-offset_;
        if (length % 2 || count != expected || !otaDecode(hex, count, data_)) return OtaResult::Invalid;
        if ((offset==0 || offset==otaAppHeader) &&
            (data_[0]!=0xe9 || !data_[1] || data_[1]>16 || data_[2]!=2 || data_[3]!=0x40)) {
            cancel();
            return OtaResult::Image;
        }
        sha_.add(data_, count);
        if (offset+count == size_) {
            uint8_t digest[32];
            sha_.finish(digest);
            if (memcmp(digest, expected_, sizeof(digest))) {
                cancel();
                return OtaResult::Hash;
            }
            // Hold the last block until explicit commit. ESP8266 Updater's
            // end(false) cancels only if the staged image is incomplete.
            tail_=count;
        } else if (!storage_.write(data_, count)) {
            cancel();
            return OtaResult::Flash;
        }
        offset_+=count;
        touched_=now;
        return OtaResult::Ok;
    }

    OtaResult commit(uint32_t now) {
        if (!active() || restarting()) return OtaResult::Busy;
        if (!tail_) return OtaResult::Offset;
        if (!storage_.write(data_, tail_) || !storage_.finish()) {
            cancel();
            return OtaResult::Flash;
        }
        restarting_=true;
        touched_=now;
        return OtaResult::Ok;
    }

    void cancel() {
        if (!active() || restarting()) return;
        storage_.cancel();
        size_=offset_=tail_=0;
    }

    void poll(uint32_t now, bool connected) {
        if (active() && !restarting() && (!connected || now-touched_>=otaTimeoutMs)) cancel();
    }

    bool rebootDue(uint32_t now) const { return restarting() && now-touched_>=750; }

private:
    Storage storage_;
    Sha256 sha_;
    uint8_t expected_[32];
    uint8_t data_[otaChunkSize];
    uint32_t size_=0, offset_=0, touched_=0;
    size_t tail_=0;
    bool restarting_=false;
};
}
