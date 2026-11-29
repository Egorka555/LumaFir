#pragma once

#include <string.h>
#include "moving_effects.h"

namespace gt_snake {
using gt_three::Rgb;
struct Options {
    Rgb first = Rgb(255,255,255);
    Rgb second = Rgb(255,0,0);
    Rgb background = Rgb(0,0,0);
    uint16_t length = 12;
    uint16_t lengthSecond = 12;
    uint16_t speed = 35; // LEDs per second
    uint16_t speedSecond = 35;
    uint16_t spacing = 0; // 0 means equal spacing
    uint16_t spacingSecond = 0;
    uint8_t count = 1;
    uint8_t countSecond = 1;
    uint8_t colorMode = 0; // single, palette, automatic
    uint8_t colorModeSecond = 0;
    uint8_t backgroundBrightness = 0;
    uint8_t interaction = 0;
    uint8_t randomMask = 7;
    uint8_t overlap = 0; // blend, first priority, second priority
    bool reverse = false;
    bool smooth = true;
    bool smoothSecond = true;
    bool fadingTail = false;
    bool fadingTailSecond = false;
    bool secondEnabled = false;
    gt_moving::ExplosionOptions explosion;
};

inline float coverage(float head, uint16_t pixel, int8_t direction, uint16_t length,
                      uint16_t count, bool smooth, bool fading) {
    if (!smooth) head = floorf(head);
    float distance = direction*(head-pixel);
    if (distance < 0) distance += count;
    float amount = 0;
    if (length == count) amount = 1;
    else if (distance <= length-1) amount = 1;
    else if (smooth && distance < length) amount = length-distance;
    else if (smooth && distance > count-1) amount = distance-(count-1);
    if (fading && amount > 0) {
        const float age = distance > count-1 ? 0 : distance;
        amount *= 1-age/length;
    }
    return amount > 0 ? amount : 0;
}

template<uint16_t Count>
class Renderer {
    Options options_;
    gt_moving::Motion motion_;
    gt_moving::Burst<Count> burst_;
    gt_moving::ExplosionOptions burstOptions_;
    bool initialized_ = false;
public:
    const gt_moving::Motion& motion() const { return motion_; }
    void invalidate() { initialized_ = false; }

    template<typename Point, typename Palette>
    bool draw(const Point* points, bool valid3d, uint32_t now, const Options& options,
              Rgb* output, Palette palette) {
        if (!output || options.length < 1 || options.length > Count ||
            options.lengthSecond < 1 || options.lengthSecond > Count ||
            options.count < 1 || options.count > gt_moving::maxStreams ||
            options.countSecond < 1 || options.countSecond > gt_moving::maxStreams) return false;
        gt_moving::MotionSpec spec;
        spec.period = Count;
        spec.speed[0] = options.speed;
        spec.speed[1] = options.speedSecond;
        spec.count[0] = options.count;
        spec.count[1] = options.secondEnabled ? options.countSecond : 0;
        spec.spacing[0] = options.spacing;
        spec.spacing[1] = options.spacingSecond;
        spec.reverse = options.reverse;
        spec.interaction = options.interaction;
        spec.randomMask = options.randomMask;
        spec.explosion = options.explosion;
        if (!initialized_ || memcmp(&options_, &options, sizeof(options))) {
            options_ = options;
            motion_.reset(spec, now);
            burst_.reset();
            initialized_ = true;
        }
        motion_.update(spec, now, [&](uint8_t action, float position, uint8_t, uint8_t, uint32_t tick) {
            burstOptions_ = options.explosion;
            if (action == 1) { burstOptions_.durationMs = 120; burstOptions_.sparks = 0; }
            const uint16_t index = uint16_t(position) < Count ? uint16_t(position) : Count-1;
            burst_.start(index, points, valid3d && options.explosion.spatial, tick, burstOptions_);
        });
        const Rgb background = gt_moving::scale(options.background,options.backgroundBrightness);
        for (uint16_t pixel = 0; pixel < Count; ++pixel) {
            Rgb sides[2] = {Rgb(),Rgb()};
            bool present[2] = {};
            for (uint8_t side = 0; side < 2; ++side) {
                const uint16_t length = side ? options.lengthSecond : options.length;
                const bool smooth = side ? options.smoothSecond : options.smooth;
                const bool fading = side ? options.fadingTailSecond : options.fadingTail;
                const uint8_t colorMode = side ? options.colorModeSecond : options.colorMode;
                for (uint8_t stream = 0; stream < spec.count[side]; ++stream) {
                    const float amount = coverage(motion_.position[side][stream],pixel,
                        motion_.direction[side][stream],length,Count,smooth,fading);
                    if (amount <= 0) continue;
                    Rgb color = side ? options.second : options.first;
                    if (colorMode == 1) color = palette(uint8_t(uint32_t(pixel)*255U/Count));
                    if (colorMode == 2) color = gt_moving::cycleColor(motion_.laps[side]+stream+side*3U);
                    gt_moving::brighten(sides[side],gt_moving::scale(color,uint8_t(amount*100)));
                    present[side] = true;
                }
            }
            output[pixel] = background;
            if (present[0] && present[1] && options.overlap == 0)
                gt_moving::brighten(output[pixel],gt_three::mix(sides[0],sides[1],128));
            else if (present[0] && (!present[1] || options.overlap != 2))
                gt_moving::brighten(output[pixel],sides[0]);
            else if (present[1]) gt_moving::brighten(output[pixel],sides[1]);
        }
        burst_.draw(points,valid3d,now,burstOptions_,output);
        return true;
    }
};
} // namespace gt_snake
