#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace gyvertwink {
// Access tokens and the pairing window.
//
// A controller built without tokens in local_config.h makes its own on first
// start and keeps them in a reserved Flash journal. The phone app receives
// them over the setup access point during first setup. Home Assistant or
// another phone receives them over the home network while a pairing window
// is open: after a successful first setup, after the button is held for 5 s,
// or when an already paired client asks for it.
constexpr size_t tokenLength = 40;          // generated tokens: base62, about 238 bits
constexpr size_t tokenCapacity = 64;        // tokens built into local_config.h may be longer
constexpr uint32_t pairingAddress = 0x336000UL;
constexpr uint32_t pairingAfterSetupMs = 600000;  // 10 min after first setup
constexpr uint32_t pairingWindowMs = 300000;      // 5 min otherwise

struct AccessTokens {
    char api[tokenCapacity + 1] = {};
    char technical[tokenCapacity + 1] = {};
    uint8_t reserved[2] = {};
};
static_assert(sizeof(AccessTokens) % 4 == 0, "Flash records must be word aligned");

inline bool validToken(const char* value) {
    const size_t length = strnlen(value, tokenCapacity + 1);
    if (length < 32 || length > tokenCapacity) return false;
    for (size_t i = 0; i < length; ++i) {
        const char c = value[i];
        if (c <= ' ' || c > '~') return false;
    }
    return true;
}

inline bool validTokens(const AccessTokens& tokens) {
    return validToken(tokens.api) && validToken(tokens.technical) &&
           strcmp(tokens.api, tokens.technical) != 0;
}

// Fill out with tokenLength base62 characters. random() must return 32
// uniformly distributed bits (ESP.random() is the hardware generator).
template <typename Random>
void makeToken(char (&out)[tokenCapacity + 1], Random&& random) {
    static const char alphabet[] =
        "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    size_t written = 0;
    while (written < tokenLength) {
        uint32_t bits = random();
        for (int i = 0; i < 5 && written < tokenLength; ++i, bits >>= 6) {
            const uint8_t value = bits & 0x3F;
            if (value < 62) out[written++] = alphabet[value];  // reject 62, 63: no bias
        }
    }
    out[tokenLength] = '\0';
}

template <typename Random>
AccessTokens makeTokens(Random&& random) {
    AccessTokens tokens;
    do {
        makeToken(tokens.api, random);
        makeToken(tokens.technical, random);
    } while (!validTokens(tokens));
    return tokens;
}

class PairingWindow {
public:
    void open(uint32_t now, uint32_t durationMs) {
        const uint32_t until = now + durationMs;
        if (!open_ || static_cast<int32_t>(until - until_) > 0) until_ = until;
        open_ = true;
    }
    void close() { open_ = false; }
    bool isOpen(uint32_t now) {
        if (open_ && static_cast<int32_t>(now - until_) >= 0) open_ = false;
        return open_;
    }
    uint32_t secondsLeft(uint32_t now) {
        return isOpen(now) ? (until_ - now + 999) / 1000 : 0;
    }

private:
    bool open_ = false;
    uint32_t until_ = 0;
};
}  // namespace gyvertwink
