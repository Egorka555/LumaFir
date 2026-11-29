#include <cassert>
#include <cmath>
#include <cstdint>
#include "spiral_3d.h"

namespace {
struct Point { uint8_t x,y,z; };
constexpr uint16_t N=395;
Point points[N];
gt_three::Rgb leds[N];
unsigned lit() {
    unsigned count=0;
    for (const auto& led:leds) if (led.r||led.g||led.b) ++count;
    return count;
}
void syntheticTree() {
    for(uint16_t i=0;i<N;i++) {
        const float a=float(i)*2.39996323f;
        const float h=float(i)/float(N-1);
        const float radius=15.f+75.f*h;
        points[i]={uint8_t(125.f+radius*std::cos(a)),
                   uint8_t(h*220.f+15.f),
                   uint8_t(125.f+radius*std::sin(a))};
    }
}
}
int main() {
    syntheticTree();
    gt_spiral::Renderer<N> engine;
    gt_spiral::Options o;
    assert(!engine.reset(static_cast<const Point*>(nullptr),N,0));
    assert(engine.reset(points,N,0));
    for(uint8_t mode=0;mode<4;mode++) {
        o.mode=mode;
        assert(engine.draw(points,N,5000,o,leds));
        if(mode==3) assert(lit()>0);
    }
    o.mode=3;
    for(uint8_t finish=0;finish<5;finish++) {
        o.finish=finish;
        for(uint8_t hold=0;hold<=30;hold+=10) {
            o.holdSeconds=hold;
            assert(engine.draw(points,N,45000,o,leds));
        }
    }
    o.finish=4;
    o.holdSeconds=0;
    assert(engine.draw(points,N,90000,o,leds));
    assert(lit()>0); // no black frame between consecutive full-tree recolors
    o.mode=2;
    o.secondEnabled=true;
    for(uint8_t collision=0;collision<4;collision++) {
        o.collision=collision;
        assert(engine.draw(points,N,23000,o,leds));
    }
    for(uint8_t count=1;count<=5;count++) {
        o.count=count;
        assert(engine.draw(points,N,6500,o,leds));
    }
    o.mode=2;
    o.collision=0;
    o.symmetric=false;
    o.phaseOffset=0;
    o.crossing=1;
    o.length=1;
    o.lengthSecond=100;
    o.width=o.widthSecond=100;
    o.first=gt_three::Rgb(255,0,0);
    o.second=gt_three::Rgb(0,0,255);
    assert(engine.draw(points,N,0,o,leds));
    bool oppositeVisible=false;
    for(const auto& led:leds)if(led.b>led.r)oppositeVisible=true;
    assert(oppositeVisible); // Priority applies at actual intersections, not to an absent primary segment.
    o=gt_spiral::Options{};
    o.mode=1;
    o.finish=0;
    o.rotationSpeed=50;
    assert(engine.draw(points,N,1234,o,leds));
    gt_three::Rgb firstFrame[N];
    for(uint16_t i=0;i<N;++i)firstFrame[i]=leds[i];
    assert(engine.draw(points,N,4567,o,leds));
    bool changed=false;
    for(uint16_t i=0;i<N;++i)
        if(firstFrame[i].r!=leds[i].r || firstFrame[i].g!=leds[i].g || firstFrame[i].b!=leds[i].b)changed=true;
    assert(changed); // Whole helix rotates independently of hidden paint completion controls.
    o.rotationSpeed=0;
    assert(engine.draw(points,N,1234,o,leds));
    for(uint16_t i=0;i<N;++i)firstFrame[i]=leds[i];
    assert(engine.draw(points,N,4567,o,leds));
    for(uint16_t i=0;i<N;++i)assert(firstFrame[i].r==leds[i].r && firstFrame[i].g==leds[i].g && firstFrame[i].b==leds[i].b);
    Point flat[N];
    o=gt_spiral::Options{};
    o.mode=0;
    o.holdSeconds=0;
    o.secondEnabled=false;
    o.first=gt_three::Rgb(255,0,0);
    assert(engine.draw(points,N,gt_spiral::duration(o.speed)*3U+500U,o,leds));
    for(const auto& led:leds)assert(led.g==0 && led.b==0);
    for (auto& p:flat) p={128,128,128};
    assert(!engine.reset(flat,N,0));
    assert(!engine.draw(flat,N,100,o,leds));
}
