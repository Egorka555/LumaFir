#pragma once

#include <new>
#include "playback.h"
#include "spatial_map.h"

namespace gyvertwink {
template<uint16_t Count>
class AdvancedRenderer {
public:
    void reset() { active_ = Effect::Solid; }
    void pause() { paused_ = true; }
#ifdef GT_SNOW_LANDING_TRACE
    void traceSnowLandings(gt_three::SnowLandingTrace trace) { snowTrace_ = trace; if (active_ == Effect::Snowfall) moving_.snow.traceLandings(trace); }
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
                if (previous != effect) { new (&moving_.ring) gt_three::Ring(); moving_.ring.reset(now); }
                return moving_.ring.draw(map.points, Count, now, o, output);
            }
            case Effect::Paint: {
                auto o = options.paint;
                o.speed = settings.speed;
                if (previous != effect) { new (&moving_.paint) gt_three::Paint<Count>(); moving_.paint.reset(now, o, Count); }
                return moving_.paint.draw(map.points, Count, now, o, output);
            }
            case Effect::Fire:
                if (previous != effect) new (&moving_.fire) gt_fire::Fire<Count>();
                if (previous != effect && !moving_.fire.reset(map.points, now)) {
                    reset();
                    return false;
                }
                moving_.fire.draw(now, settings.speed, options.fire, output, palette, gt_fire::sparkCount(settings.scale));
                return true;
            case Effect::Snowfall:
                if (previous != effect) {
                    new (&moving_.snow) gt_three::Snow<Count,24,12>();
#ifdef GT_SNOW_LANDING_TRACE
                    moving_.snow.traceLandings(snowTrace_);
#endif
                }
                if (previous != effect && !moving_.snow.reset(map.points, Count, now, options.snow.topIsLowY)) return false;
                return moving_.snow.draw(map.points, Count, now, options.snow, output);
            case Effect::Spiral:
                if (!map.valid() || map.dimensions != 3) { reset(); return false; }
                if (previous != effect) {
                    new (&moving_.spiral) gt_spiral::Renderer<Count>();
                    if (!moving_.spiral.reset(map.points, Count, now)) {
                        reset();
                        return false;
                    }
                }
                return moving_.spiral.draw(map.points, Count, now, options.spiral, output, palette);
            case Effect::Snake:
                if (previous != effect) new (&moving_.snake) gt_snake::Renderer<Count>();
                return moving_.snake.draw(map.points, map.valid() && map.dimensions == 3 && gt_spiral::validGeometry(map.points, Count),
                                          now, options.snake, output, palette);
            default:
                return false;
        }
    }

private:
    Effect active_ = Effect::Solid;
    uint32_t lastTick_ = 0;
    uint32_t clock_ = 0;
    bool paused_ = false;
#ifdef GT_SNOW_LANDING_TRACE
    gt_three::SnowLandingTrace snowTrace_ = nullptr;
#endif
    // Each normal/preview renderer has exactly one active algorithm. Copying
    // the renderer for preview confirmation copies its complete active state.
    union MovingRenderer {
        gt_fire::Fire<Count> fire;
        gt_three::Ring ring;
        gt_three::Paint<Count> paint;
        gt_three::Snow<Count,24,12> snow;
        gt_spiral::Renderer<Count> spiral;
        gt_snake::Renderer<Count> snake;
        MovingRenderer() {}
        ~MovingRenderer() {}
    } moving_;
};
}  // namespace gyvertwink
