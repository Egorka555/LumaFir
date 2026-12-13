#include <cassert>
#include <chrono>
#include <cstdio>
#include "advanced_render.h"

int main() {
    gyvertwink::SpatialMap<395> map{};
    map.ledCount = 395; map.dimensions = 3;
    for (unsigned i = 0; i < 395; ++i)
        map.points[i] = {uint8_t(i*71),uint8_t(i*251),uint8_t(i*37)};
    gyvertwink::AdvancedOptions options;
    options.snake.secondEnabled = true;
    options.snake.count = options.snake.countSecond = 5;
    options.snake.speed = options.snake.speedSecond = 395;
    options.snake.interaction = 2;
    options.snake.explosion.sparks = 40;
    options.snake.explosion.durationMs = 10000;
    options.spiral.count = options.spiral.countSecond = 5;
    options.spiral.travelSpeed = options.spiral.travelSpeedSecond = 200;
    options.spiral.interaction = 2;
    options.spiral.explosion.sparks = 40;
    options.spiral.explosion.durationMs = 10000;
    gyvertwink::EffectSettings common;
    gt_three::Rgb pixels[395];
    volatile unsigned digest = 0;
    for (unsigned scenario = 0; scenario < 5; ++scenario) {
        gyvertwink::AdvancedRenderer<395> renderer;
        const auto effect = scenario == 4 ? gyvertwink::Effect::Snake : gyvertwink::Effect::Spiral;
        options.spiral.mode = scenario;
        const auto start = std::chrono::steady_clock::now();
        for (uint32_t frame = 0; frame < 600; ++frame) {
            assert(renderer.draw(effect, map, frame*33, common, options, pixels));
            digest += pixels[frame%395].r;
        }
        const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
        printf("HOST ONLY: scenario=%u, 395 LEDs, 600 frames, mean=%lld us/frame\n",scenario,static_cast<long long>(elapsed/600));
    }
    printf("Renderer=%zu bytes, shared normal/preview state=%zu bytes; digest=%u\n",
           sizeof(gyvertwink::AdvancedRenderer<395>),2*sizeof(gyvertwink::AdvancedRenderer<395>),digest);
    puts("PASS: bounded worst-case host workload; ESP8266 FPS, heap and Wi-Fi latency require physical testing");
}
