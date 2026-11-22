#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "gyvertwink_three_effects.h"
using namespace gt_three;

struct XYZ {uint8_t x,y,z;};
static const uint16_t N=395;
static XYZ points[N];
static Rgb pixels[N];
static void geometry() {
    // Synthetic 3D tapered cylinder, densely sampled in height with uneven azimuth.
    for(uint16_t i=0;i<N;++i){
        uint8_t y=uint8_t((uint32_t(i)*255)/(N-1));
        int16_t radius=uint8_t(55-(uint16_t(y)*42U)/255U);
        float angle=float(i%49)*6.2831853f/49.f;
        points[i]={uint8_t(127+radius*cosf(angle)),y,uint8_t(127+radius*sinf(angle))};
    }
}
int main() {
    geometry();
    { // Rings: only 1-3 bands; phase wraps and brightness stays tied to LED, not color.
        Ring ring; RingOptions o; o.count=3;o.scale=100;o.speed=60;o.breathe=false;
        assert(ring.draw(points,N,1000,o,pixels));
        int red=0,white=0;
        for(uint16_t i=0;i<N;++i){
            if(pixels[i].r>220&&pixels[i].g<10) ++red;
            if(pixels[i].r>220&&pixels[i].g>220) ++white;
        }
        assert(red>0 && white>0);  // background gaps remain with three thick rings
        o.breathe=true;o.minBrightness=30;o.maxBrightness=30;
        assert(ring.draw(points,N,1000,o,pixels));
        for(uint16_t i=0;i<N;++i) assert(pixels[i].r>=73 && pixels[i].r<=78);
        o.minBrightness=100;o.maxBrightness=100;
        assert(ring.draw(points,N,1000,o,pixels));
        for(uint16_t i=0;i<N;++i) assert(pixels[i].r==255);
        o.breathe=false;o.count=0;assert(ring.draw(points,N,1000,o,pixels));
        o.count=3;assert(ring.draw(points,N,1000,o,pixels));
    }
    { // Paint: never reverts an already painted pixel even as the boundary moves.
        Paint<500> p;PaintOptions o; o.speed=80;o.colorCount=3;
        o.colors[0]=Rgb(255,0,0);o.colors[1]=Rgb(0,0,255);o.colors[2]=Rgb(0,255,0);
        o.border=PaintBorder::Wavy;o.irregularity=100;o.softEdge=true;
        o.direction=PaintDirection::Alternate; o.holdSeconds=0;
        p.reset(0,o,N);
        static Rgb previous[N];
        assert(p.draw(points,N,0,o,pixels));
        memcpy(previous,pixels,sizeof(pixels));
        const uint32_t duration=25000UL-uint32_t(o.speed)*225U;
        for(uint32_t t=100;t<=duration+200;t+=100) {
            assert(p.draw(points,N,t,o,pixels));
            for(uint16_t i=0;i<N;++i) {
                // Red -> blue: red can only decrease, blue can only increase.
                assert(pixels[i].r<=previous[i].r);
                assert(pixels[i].b>=previous[i].b);
            }
            memcpy(previous,pixels,sizeof(pixels));
            if(p.holding()) break;
        }
        assert(p.holding());
        p.draw(points,N,duration+100,o,pixels);
        assert(p.cycle()==1); // second color proceeds after first completed
    }
    { // Snow: capped to bottom third, continuous snowfall, all four endings.
        Snow<500,24,12> snow;
        SnowOptions o;o.run=SnowRun::FillBottomThird;o.fillSpeed=100;
        o.fallSpeed=40;o.intensity=60;o.clear=SnowEnd::DominoAvalanche;
        o.flake=SnowFlake::MeteorThree;o.sway=true;
        assert(snow.reset(points,N,0));
        bool seenFull=false,seenClearing=false,seenRestart=false;
        for(uint32_t t=0;t<240000;t+=33) {
            assert(snow.draw(points,N,t,o,pixels));
            assert(snow.fillLevel()<=85);
            if(snow.fillLevel()==85) seenFull=true;
            if(snow.clearing()) seenClearing=true;
            if(seenClearing && !snow.clearing() && snow.fillLevel()<85) {seenRestart=true;break;}
        }
        assert(seenFull&&seenClearing&&seenRestart);
        o.run=SnowRun::NoAccumulation;
        for(uint32_t t=60000;t<62000;t+=33) {
            snow.draw(points,N,t,o,pixels);
            assert(snow.fillLevel()==0 && !snow.clearing());
        }
        for(int end=0;end<5;++end) {
            Snow<500,24,12> snow2;
            o.run=SnowRun::FillTree;o.clear=static_cast<SnowEnd>(end);o.fillSpeed=100;
            assert(snow2.reset(points,N,0));
            bool ended=false;
            for(uint32_t t=0;t<240000;t+=33) {
                snow2.draw(points,N,t,o,pixels);
                if(snow2.clearing()) ended=true;
                if(ended && !snow2.clearing()) break;
            }
            assert(ended);
        }
    }
    printf("PASS: ring, paint, snowfall synthetic geometry / state tests\n");
}
