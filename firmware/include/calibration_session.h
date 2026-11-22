#pragma once

#include <stdint.h>

namespace gyvertwink {
class CalibrationSession {
public:
    bool start(uint32_t session, uint32_t now) {
        if (session_ || !session) return false;
        session_ = session;
        deadline_ = now + idleTimeoutMs;
        return true;
    }

    bool active() const { return session_ != 0; }

    bool matches(uint32_t session, uint32_t now) const {
        return session_ && session_ == session &&
               static_cast<int32_t>(now - deadline_) < 0;
    }

    bool select(uint32_t session, int index, uint16_t ledCount, uint32_t now) {
        if (!matches(session, now) || index < -1 || index >= ledCount) return false;
        deadline_ = now + idleTimeoutMs;
        return true;
    }

    bool expired(uint32_t now) const {
        return active() && static_cast<int32_t>(now - deadline_) >= 0;
    }

    void finish() { session_ = 0; }

private:
    static constexpr uint32_t idleTimeoutMs = 12000;
    uint32_t session_ = 0;
    uint32_t deadline_ = 0;
};
}  // namespace gyvertwink
