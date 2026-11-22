#pragma once

#include <stdint.h>
#include <time.h>

namespace gyvertwink {
constexpr uint8_t scheduleSlots = 14;
constexpr int64_t validClockAfter = 1704067200L;

struct ScheduleEvent {
    uint16_t minute = 0;
    uint8_t days = 0;
    bool on = false;
};

struct Schedule {
    ScheduleEvent events[scheduleSlots];
    char timezone[64] = "UTC0";
    uint8_t count = 0;
    bool enabled = false;
};

inline bool valid(const Schedule& schedule) {
    if (schedule.count > scheduleSlots || !schedule.timezone[0] ||
        schedule.timezone[sizeof(schedule.timezone) - 1] != '\0') return false;
    for (uint8_t i = 0; i < schedule.count; ++i) {
        const auto& event = schedule.events[i];
        if (event.minute >= 1440 || !event.days || event.days > 127) return false;
        for (uint8_t j = 0; j < i; ++j) {
            const auto& earlier = schedule.events[j];
            if (earlier.minute == event.minute && (earlier.days & event.days)) return false;
        }
    }
    return true;
}

class ScheduleClock {
public:
    void reset() {
        minute_ = -1;
        fired_ = 0;
        date_ = -1;
    }

    bool poll(const Schedule& schedule, int64_t unixSeconds, const tm& local, bool& power) {
        if (!schedule.enabled || unixSeconds < validClockAfter) return false;
        const int64_t minute = unixSeconds / 60;
        if (minute == minute_) return false;
        const bool initialSync = minute_ < 0;
        minute_ = minute;
        const int date = local.tm_year * 366 + local.tm_yday;
        if (date != date_) {
            date_ = date;
            fired_ = 0;
        }
        if (initialSync) return false;
        const uint8_t day = 1 << ((local.tm_wday + 6) % 7);
        const uint16_t minuteOfDay = local.tm_hour * 60 + local.tm_min;
        for (uint8_t i = 0; i < schedule.count; ++i) {
            const auto& event = schedule.events[i];
            if (event.minute == minuteOfDay && (event.days & day) && !(fired_ & (1 << i))) {
                fired_ |= 1 << i;
                power = event.on;
                return true;
            }
        }
        return false;
    }

private:
    int64_t minute_ = -1;
    uint16_t fired_ = 0;
    int date_ = -1;
};
}  // namespace gyvertwink
