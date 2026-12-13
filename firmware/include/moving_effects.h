#pragma once

#include <math.h>
#include <stdint.h>
#include "gyvertwink_three_effects.h"

namespace gt_moving {
using gt_three::Rgb;
constexpr uint8_t maxStreams = 5;
constexpr uint8_t maxSparks = 40;
constexpr uint8_t maxBurstCenters = 5;

inline float wrap(float position, float period) {
    position = fmodf(position, period);
    return position < 0 ? position + period : position;
}

inline Rgb scale(Rgb color, uint8_t percent) {
    return Rgb(uint16_t(color.r)*percent/100U, uint16_t(color.g)*percent/100U,
               uint16_t(color.b)*percent/100U);
}

inline void brighten(Rgb& target, Rgb value) {
    if (value.r > target.r) target.r = value.r;
    if (value.g > target.g) target.g = value.g;
    if (value.b > target.b) target.b = value.b;
}

inline Rgb cycleColor(uint32_t index) {
    static const Rgb colors[] = {Rgb(255,0,0), Rgb(0,255,255), Rgb(255,255,0),
        Rgb(0,0,255), Rgb(255,0,255), Rgb(0,255,0), Rgb(255,255,255)};
    return colors[index % 7U];
}

struct ExplosionOptions {
    Rgb color = Rgb(255,200,80);
    uint16_t durationMs = 1400;
    uint16_t pauseMs = 300;
    uint8_t intensity = 80;
    uint8_t radius = 65;
    uint8_t sparks = 20;
    uint8_t speed = 65;
    uint8_t fade = 75;
    bool pauseAll = true;
    bool spatial = true;
};

struct MotionSpec {
    float period = 395;
    float speed[2] = {35,35};
    float spacing[2] = {0,0};
    uint8_t count[2] = {1,1};
    bool reverse = false;
    float secondOffset = 0;
    uint8_t interaction = 0; // pass, bounce, explosion, random
    uint8_t randomMask = 7;
    ExplosionOptions explosion;
};

// This state operates only on positions and velocities. Each renderer supplies
// its own mapping from a meeting position to real LEDs and XYZ coordinates.
class Motion {
public:
    float position[2][maxStreams] = {};
    int8_t direction[2][maxStreams] = {};
    uint32_t laps[2] = {};
    uint32_t meetings = 0;
    uint32_t explosions = 0;
    uint32_t motionMs = 0;
    bool paused = false;

    void reset(const MotionSpec& spec, uint32_t now) {
        last_ = now;
        restartIn_ = 0;
        meetings = explosions = 0;
        motionMs = 0;
        laps[0] = laps[1] = 0;
        initialize(spec);
    }

    template<typename OnMeeting>
    void update(const MotionSpec& spec, uint32_t now, OnMeeting onMeeting) {
        uint32_t elapsed = now - last_;
        last_ = now;
        // Bound catch-up work after an unusually long blocking SDK operation.
        if (elapsed > 1000) elapsed = 1000;
        if (restartIn_) {
            if (elapsed < restartIn_) {
                restartIn_ -= elapsed;
                if (paused) return;
            } else {
                elapsed -= restartIn_;
                restartIn_ = 0;
                paused = false;
                initialize(spec);
            }
        }
        while (elapsed) {
            const uint32_t step = elapsed > 20 ? 20 : elapsed;
            elapsed -= step;
            advance(spec, step, now, onMeeting);
            if (paused) break;
        }
    }

private:
    uint32_t last_ = 0;
    uint32_t restartIn_ = 0;
    bool latched_[maxStreams][maxStreams] = {};

    void initialize(const MotionSpec& spec) {
        paused = false;
        for (uint8_t side = 0; side < 2; ++side) {
            const uint8_t count = spec.count[side];
            const float spacing = spec.spacing[side] > 0 ? spec.spacing[side] : spec.period/(count ? count : 1);
            const int8_t sign = (side == 0) != spec.reverse ? 1 : -1;
            for (uint8_t i = 0; i < maxStreams; ++i) {
                direction[side][i] = sign;
                const float start = sign > 0 ? 0 : spec.period - 1;
                position[side][i] = wrap(start - sign*i*spacing +
                    (side ? spec.secondOffset : 0), spec.period);
            }
        }
        for (auto& row : latched_) for (auto& value : row) value = false;
    }

    uint8_t action(const MotionSpec& spec) const {
        if (spec.interaction != 3) return spec.interaction;
        uint8_t choices[3], count = 0;
        for (uint8_t i = 0; i < 3; ++i) if (spec.randomMask & (1U << i)) choices[count++] = i;
        return count ? choices[gt_three::hash32(meetings+123U) % count] : 0;
    }

    template<typename OnMeeting>
    void advance(const MotionSpec& spec, uint32_t milliseconds, uint32_t now, OnMeeting onMeeting) {
        motionMs += milliseconds;
        float previous[2][maxStreams];
        const float seconds = milliseconds * 0.001f;
        for (uint8_t side = 0; side < 2; ++side) {
            for (uint8_t i = 0; i < spec.count[side]; ++i) {
                previous[side][i] = position[side][i];
                const float next = position[side][i] + direction[side][i]*spec.speed[side]*seconds;
                position[side][i] = wrap(next, spec.period);
                if (i == 0 && (next < 0 || next >= spec.period)) ++laps[side];
            }
        }
        bool freeze = false;
        for (uint8_t a = 0; a < spec.count[0]; ++a) {
            for (uint8_t b = 0; b < spec.count[1]; ++b) {
                const float relative = direction[0][a]*spec.speed[0] - direction[1][b]*spec.speed[1];
                const float separation = wrap(previous[1][b]-previous[0][a], spec.period);
                if (latched_[a][b]) {
                    const float gap = separation < spec.period-separation ? separation : spec.period-separation;
                    if (gap > 0.5f) latched_[a][b] = false;
                    continue;
                }
                if (relative == 0) continue;
                const float distance = relative > 0 ? separation : wrap(-separation, spec.period);
                if (distance > fabsf(relative)*seconds) continue;
                const float contactTime = distance/fabsf(relative);
                const float contact = wrap(previous[0][a] + direction[0][a]*spec.speed[0]*contactTime, spec.period);
                const uint8_t selected = action(spec);
                latched_[a][b] = true;
                ++meetings;
                if (selected == 1) {
                    direction[0][a] = -direction[0][a];
                    direction[1][b] = -direction[1][b];
                    const float remaining = seconds-contactTime;
                    position[0][a] = wrap(contact + direction[0][a]*spec.speed[0]*remaining, spec.period);
                    position[1][b] = wrap(contact + direction[1][b]*spec.speed[1]*remaining, spec.period);
                }
                if (selected == 2 && !restartIn_) {
                    ++explosions;
                    restartIn_ = uint32_t(spec.explosion.durationMs)+spec.explosion.pauseMs;
                    freeze = spec.explosion.pauseAll;
                }
                if (selected) onMeeting(selected, contact, a, b, now);
            }
        }
        paused = freeze;
    }
};

template<uint16_t Count>
class Burst {
    struct Center { uint16_t index; uint8_t x, y, z; };
    Center centers_[maxBurstCenters];
    uint8_t centerCount_ = 0;
    uint32_t started_ = 0;
    uint32_t seed_ = 0;
public:
    void reset() { centerCount_ = 0; }
    bool active(uint32_t now, const ExplosionOptions& options) const {
        return centerCount_ && now-started_ < options.durationMs;
    }
    template<typename Point>
    void start(uint16_t index, const Point* points, bool spatial, uint32_t now,
               const ExplosionOptions& options) {
        if (!active(now, options)) { centerCount_ = 0; started_ = now; ++seed_; }
        if (centerCount_ == maxBurstCenters) return;
        for (uint8_t i = 0; i < centerCount_; ++i) if (centers_[i].index == index) return;
        auto& center = centers_[centerCount_++];
        center.index = index;
        center.x = spatial ? points[index].x : 0;
        center.y = spatial ? points[index].y : 0;
        center.z = spatial ? points[index].z : 0;
    }
    template<typename Point>
    void draw(const Point* points, bool valid3d, uint32_t now, const ExplosionOptions& options, Rgb* output) const {
        if (!active(now, options)) return;
        const uint32_t age = now-started_;
        const uint32_t life = options.durationMs;
        const uint8_t decay = uint8_t(100U - (uint64_t(age)*options.fade/life));
        const Rgb color = scale(scale(options.color, options.intensity), decay);
        const bool spatial = valid3d && options.spatial;
        const uint32_t extent = (uint64_t(age)*(options.speed+10U)*options.radius)/(life*110U);
        for (uint8_t spark = 0; spark < options.sparks; ++spark) {
            const auto& center = centers_[spark % centerCount_];
            const uint32_t hash = gt_three::hash32(seed_*7919U+spark*15485863U);
            if (!spatial) {
                const float travel = Count*extent/100.0f;
                const float point = center.index + ((hash & 1U) ? travel : -travel);
                const int16_t pixel = int16_t(floorf(point));
                if (pixel >= 0 && pixel < Count) brighten(output[pixel], color);
                if (pixel+1 >= 0 && pixel+1 < Count) brighten(output[pixel+1], scale(color,50));
                continue;
            }
            const int16_t dx = int16_t(hash & 255U)-127;
            const int16_t dy = int16_t((hash >> 8) & 255U)-127;
            const int16_t dz = int16_t((hash >> 16) & 255U)-127;
            const int16_t x = center.x + dx*int32_t(extent)*2/100;
            const int16_t y = center.y + dy*int32_t(extent)*2/100;
            const int16_t z = center.z + dz*int32_t(extent)*2/100;
            uint32_t closest = UINT32_MAX;
            uint16_t selected = 0;
            for (uint16_t i = 0; i < Count; ++i) {
                const int32_t a = int32_t(points[i].x)-x, b = int32_t(points[i].y)-y, c = int32_t(points[i].z)-z;
                const uint32_t distance = a*a+b*b+c*c;
                if (distance < closest) { closest = distance; selected = i; }
            }
            // Sparse physical maps use the closest real LED, with distance falloff.
            if (closest < 3600U) brighten(output[selected], scale(color,uint8_t(100U-closest/36U)));
        }
        if (age < 100) for (uint8_t i = 0; i < centerCount_; ++i)
            brighten(output[centers_[i].index], scale(options.color,options.intensity));
    }
};
} // namespace gt_moving
