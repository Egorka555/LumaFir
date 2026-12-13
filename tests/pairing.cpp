#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "pairing.h"

using namespace gyvertwink;

namespace {
struct Counter {
    uint32_t state = 1;
    uint32_t operator()() {  // xorshift32, deterministic for the test
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
};
}  // namespace

int main() {
    {  // Generated tokens are 40 base62 characters and differ.
        Counter random;
        const AccessTokens tokens = makeTokens(random);
        assert(strlen(tokens.api) == tokenLength && strlen(tokens.technical) == tokenLength);
        for (size_t i = 0; i < tokenLength; ++i) {
            const char c = tokens.api[i];
            assert((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'));
        }
        assert(validTokens(tokens));
        const AccessTokens other = makeTokens(random);
        assert(strcmp(tokens.api, other.api) != 0);
    }
    {  // A random source that only gives rejected values still terminates once it changes.
        uint32_t calls = 0;
        AccessTokens tokens;
        makeToken(tokens.api, [&calls]() -> uint32_t { return ++calls < 3 ? 0xFFFFFFFFUL : 0x12345678UL * calls; });
        assert(strlen(tokens.api) == tokenLength);
    }
    {  // Validation rejects short, equal and blank tokens.
        AccessTokens tokens;
        assert(!validTokens(tokens));
        strcpy(tokens.api, "0123456789abcdef0123456789abcdef");
        strcpy(tokens.technical, "0123456789abcdef0123456789abcdef");
        assert(!validTokens(tokens));
        tokens.technical[0] = 'X';
        assert(validTokens(tokens));
        tokens.technical[5] = ' ';
        assert(!validTokens(tokens));
        strcpy(tokens.technical, "short");
        assert(!validTokens(tokens));
    }
    {  // The window opens, extends, never shrinks and closes on time, across millis() wrap.
        PairingWindow window;
        assert(!window.isOpen(0));
        const uint32_t start = 0xFFFFF000UL;
        window.open(start, pairingWindowMs);
        assert(window.isOpen(start + 1000) && window.secondsLeft(start) == pairingWindowMs / 1000);
        window.open(start + 1000, 1000);  // shorter request keeps the longer window
        assert(window.isOpen(start + pairingWindowMs - 1));
        assert(!window.isOpen(start + pairingWindowMs));
        assert(window.secondsLeft(start + pairingWindowMs) == 0);
        window.open(10, pairingAfterSetupMs);
        window.close();
        assert(!window.isOpen(11));
    }
    return 0;
}
