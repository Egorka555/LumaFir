#pragma once

#include "playback.h"
#include "spatial_map.h"

namespace gyvertwink {
template<uint16_t Count>
class AdvancedRenderer {
public:
    void reset() { active_ = Effect::Solid; }
    void pause() { paused_ = true; }
#ifdef GT_SNOW_LANDING_TRACE
    void traceSnowLandings(gt_three::SnowLandingTrace trace) { snow_.traceLandings(trace); }
#endif

    template<typename Palette = gt_fire::WarmPalette>
    bool draw(Effect effect, const SpatialMap<Count>& map, uint32_t now,
              const EffectSettings& settings, const AdvancedOptions& options, gt_three::Rgb* output, Palette palette = {}) {
        const auto previous = active_;
        active_ = effect;
        if (previous != effect) clock_ = now;
        else if (!paused_) clock_ += now - lastTick_;
        lastTick_ = now;
        paused_ = false;
        now = clock_;
        switch (effect) {
            case Effect::Ring: {
                auto o = options.ring;
                o.speed = settings.speed;
                o.scale = settings.scale;
                o.reverse = settings.reverse;
                if (previous != effect) ring_.reset(now);
                return ring_.draw(map.points, Count, now, o, output);
            }
            case Effect::Paint: {
                auto o = options.paint;
                o.speed = settings.speed;
                if (previous != effect) paint_.reset(now, o, Count);
                return paint_.draw(map.points, Count, now, o, output);
            }
            case Effect::Fire:
                if (previous != effect && !fire_.reset(map.points, now)) {
                    reset();
                    return false;
                }
                fire_.draw(now, settings.speed, options.fire, output, palette, gt_fire::sparkCount(settings.scale));
                return true;
            case Effect::Snowfall:
                if (previous != effect && !snow_.reset(map.points, Count, now, options.snow.topIsLowY)) return false;
                return snow_.draw(map.points, Count, now, options.snow, output);
            case Effect::Spiral: {
                auto o = options.spiral;
                o.speed = settings.speed;
                o.reverseDirection = settings.reverse;
                if (settings.palette && o.rainbow) {
                    o.colorCount = 8;
                    for (uint8_t i = 0; i < 8; ++i) o.colors[i] = palette(uint8_t(i*255U/7U));
                }
                if (previous != effect && !spiral_.reset(map.points, Count, now)) return false;
                return spiral_.draw(map.points, Count, now, o, output);
            }
            default:
                return false;
        }
    }

private:
    Effect active_ = Effect::Solid;
    uint32_t lastTick_ = 0;
    uint32_t clock_ = 0;
    bool paused_ = false;
    gt_fire::Fire<Count> fire_;
    gt_three::Ring ring_;
    gt_three::Paint<Count> paint_;
    gt_three::Snow<Count, 24, 12> snow_;
    gt_spiral::Renderer<Count> spiral_;
};
}  // namespace gyvertwink
