#pragma once

#include "gyvertwink_three_effects.h"

namespace gt_fire {
struct Options {
    uint8_t height = 65;
    uint8_t intensity = 75;
    uint8_t flicker = 40;
};

constexpr uint8_t maxSparks = 10;
constexpr uint8_t defaultSparks = 4;

// Fire had no scale control. Its existing scale byte now stores a count + 1
// without changing Flash layouts. Legacy values, including 100, use the default.
constexpr uint8_t sparkCount(uint8_t scale) {
    return scale >= 1 && scale <= maxSparks+1U ? scale-1U : defaultSparks;
}

struct WarmPalette {
    gt_three::Rgb operator()(uint8_t heat) const {
        using gt_three::Rgb;
        if (heat < 128) return gt_three::mix(Rgb(0,0,0), Rgb(218,16,0), heat*2);
        if (heat < 208) return gt_three::mix(Rgb(218,16,0), Rgb(255,112,0), (heat-128)*255U/80);
        return gt_three::mix(Rgb(255,112,0), Rgb(255,224,72), (heat-208)*255U/47);
    }
};

// Inspired by AlexGyver/FireFX (MIT): upward transport with interpolation
// and coherent variation mapped to a warm ramp. This works in mapped polar
// coordinates with a time delay for rising heat; it has no virtual LED grid.
template<uint16_t Count>
class Fire {
    static constexpr uint8_t sources = 16;
    uint16_t azimuth_[Count];
    uint8_t height_[Count];
    uint32_t phase_ = 0, lastMs_ = 0;
    struct Spark {
        uint32_t start;
        uint32_t duration;
        uint16_t angle;
        int16_t drift;
        uint8_t base;
    };
    Spark sparks_[maxSparks];
    uint16_t launchPoints_[sources];
    uint8_t launchCount_ = 0, activeSparks_ = 0;
    uint32_t rng_ = 0;

    uint32_t random() {
        rng_ = gt_three::hash32(rng_ + 0x9e3779b9UL);
        return rng_;
    }

    void ignite(Spark& spark) {
        const uint16_t led = launchPoints_[random()%launchCount_];
        spark.base = height_[led];
        spark.angle = azimuth_[led];
        spark.drift = int32_t(random()%12401U)-6200;
        spark.duration = 56000U+random()%60001U;
    }

    uint16_t sparkLed(uint16_t angle, uint8_t height, uint8_t& distance) const {
        uint16_t best = Count;
        uint16_t score = 65535;
        for (uint16_t i=0; i<Count; ++i) {
            const int16_t vertical = int16_t(height_[i])-height;
            const uint8_t gap = vertical<0 ? -vertical : vertical;
            if (gap>16) continue;
            const uint16_t turn = azimuth_[i]-angle;
            const uint16_t azimuthGap = turn>32768U ? 0U-turn : turn;
            if (azimuthGap>9500U) continue;
            const uint16_t candidate = uint16_t(gap)*360U+azimuthGap;
            if (candidate<score) {
                score=candidate;
                distance=gap;
                best=i;
            }
        }
        return best;
    }

    template<typename Palette>
    void drawSparks(uint8_t count, uint8_t intensity, gt_three::Rgb* out, Palette palette) {
        if (count>maxSparks) count=maxSparks;
        for (uint8_t i=activeSparks_; i<count; ++i) {
            sparks_[i].start = phase_+(i ? 9000U+random()%130000U : 0U);
            sparks_[i].duration = 0;
        }
        activeSparks_=count;
        if (!count || !intensity || !launchCount_) return;

        const auto color=palette(255);
        for (uint8_t i=0; i<count; ++i) {
            auto& spark = sparks_[i];
            if (int32_t(phase_-spark.start)<0) continue;
            if (!spark.duration) ignite(spark);
            const uint32_t age=phase_-spark.start;
            if (age>=spark.duration) {
                spark.duration=0;
                spark.start=phase_+15000U+random()%65000U;
                continue;
            }
            const uint8_t height=spark.base+(255U-spark.base)*age/spark.duration;
            const uint16_t angle=spark.angle+int32_t(spark.drift)*int32_t(age)/int32_t(spark.duration);
            uint8_t gap=0;
            const auto led=sparkLed(angle,height,gap);
            if (led==Count) continue;
            // Fade as the spark reaches the crown and when it passes a gap.
            const uint8_t crown=height<=210 ? 255 : (255U-height)*255U/45U;
            const uint8_t strength=uint16_t(crown)*(255U-8U*gap)/255U;
            const auto light=gt_three::dim(color,uint16_t(strength)*intensity/100U);
            out[led]=gt_three::maxColors(out[led],light);
        }
    }

    static uint8_t smooth(uint8_t t) {
        return (uint32_t(t)*t*(765U-2U*t)+32512U)/65025U;
    }

    static uint8_t field(uint16_t angle, uint32_t clock, uint8_t timeShift, uint32_t seed) {
        const uint8_t left = angle >> 12;
        const uint8_t right = (left+1U) & (sources-1);
        const uint8_t between = smooth(uint8_t(angle >> 4));
        const uint16_t tick = clock >> timeShift;
        const uint8_t elapsed = smooth(uint8_t(clock >> (timeShift-8)));
        const auto sample = [left,right,between,seed](uint16_t time) {
            const uint32_t key = seed + uint32_t(time)*sources;
            return gt_three::mix8(uint8_t(gt_three::hash32(key+left)),
                                  uint8_t(gt_three::hash32(key+right)), between);
        };
        return gt_three::mix8(sample(tick),sample(tick+1U),elapsed);
    }

public:
    template<typename Point>
    bool reset(const Point* points, uint32_t now) {
        uint8_t top,bottom;
        if (!gt_three::scanY(points, Count, top, bottom)) return false;
        uint8_t minX=255,maxX=0,minZ=255,maxZ=0;
        for (uint16_t i=0; i<Count; ++i) {
            if (points[i].x < minX) minX=points[i].x;
            if (points[i].x > maxX) maxX=points[i].x;
            if (points[i].z < minZ) minZ=points[i].z;
            if (points[i].z > maxZ) maxZ=points[i].z;
        }
        const int16_t centerX=(uint16_t(minX)+maxX)/2;
        const int16_t centerZ=(uint16_t(minZ)+maxZ)/2;
        uint16_t bases[sources];
        for (auto& index : bases) index=Count;
        for (uint16_t i=0; i<Count; ++i) {
            const float angle = atan2f(int16_t(points[i].z)-centerZ,int16_t(points[i].x)-centerX);
            const int32_t turn = int32_t(angle*(65536.0f/6.2831853f));
            azimuth_[i] = uint16_t(turn);
            height_[i] = 255U-gt_three::normalizedY(points[i].y,top,bottom,true);
            auto& base = bases[azimuth_[i] >> 12];
            if (height_[i]<=40 && (base==Count || height_[i]<height_[base])) base=i;
        }
        launchCount_=0;
        for (auto index : bases) {
            if (index!=Count) launchPoints_[launchCount_++]=index;
        }
        activeSparks_=0;
        rng_=gt_three::hash32(now ^ 0xc750ad69UL);
        phase_ = now*50UL;
        lastMs_ = now;
        return true;
    }

    template<typename Palette>
    void draw(uint32_t now, uint8_t speed, const Options& options, gt_three::Rgb* out, Palette palette,
              uint8_t sparks = 0) {
        phase_ += (now-lastMs_)*uint32_t(speed);
        lastMs_ = now;
        const uint16_t reach = 28U + uint16_t(options.height)*227U/100U;
        const uint16_t intensity = options.intensity;
        for (uint16_t i=0; i<Count; ++i) {
            const uint16_t h=height_[i];
            if (h >= reach || !intensity) { out[i] = gt_three::Rgb{}; continue; }
            // Sample the source at an earlier time higher on the tree.
            // Adjacent angular sources blend, including at the wrap seam.
            const uint32_t rising = phase_ - uint32_t(h)*176U;
            const uint16_t bend = uint16_t(azimuth_[i] + uint32_t(h)*19U);
            const uint8_t shape = field(bend,rising,15,0xa68b9287UL);
            const uint16_t level=(uint32_t(h)*255U)/reach;
            const int16_t front=86 + uint16_t(shape)*145U/255U + intensity*36U/100U;
            uint8_t alpha=gt_three::clamp8((front-int16_t(level))*4);
            if (!alpha) { out[i] = gt_three::Rgb{}; continue; }
            const uint16_t base=235U+shape/12U;
            uint8_t heat=gt_three::clamp8(int32_t(base)-int32_t(level)*183/255);
            if (options.flicker) {
                const auto flicker=field(uint16_t(bend*3U),rising,13,0x8ee31cc1UL);
                const auto change=(int16_t(flicker)-128)*int16_t(options.flicker)/320;
                heat=gt_three::clamp8(int16_t(heat)+change);
                alpha=gt_three::clamp8(int16_t(alpha)+change);
            }
            const uint8_t strength=uint16_t(alpha)*intensity/100U;
            out[i]=gt_three::dim(palette(heat),strength);
        }
        drawSparks(sparks, options.intensity, out, palette);
    }
};
}
