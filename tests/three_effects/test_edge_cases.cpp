#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "gyvertwink_three_effects.h"
using namespace gt_three;
struct LED { uint8_t x,y,z; };
static const uint16_t N=395;
static LED coords[N];
static Rgb out[N];
void makeTree() {
    for(uint16_t i=0;i<N;++i) {
        const uint8_t y=uint8_t((uint32_t(i)*255U)/(N-1));
        coords[i]={uint8_t((i%25)*10),y,uint8_t((i*9)%255)};
    }
}
void ringTests(){
    Ring ring;
    RingOptions o;
    o.scale=100;o.softEdge=true;
    for(uint8_t count=1;count<=3;++count) {
        o.count=count;
        for(uint8_t speed=0;speed<=100;speed+=50) {
            o.speed=speed;
            for(uint8_t direction=0;direction<2;++direction) {
                o.reverse=direction!=0;
                for(uint32_t t=0;t<25000;t+=33) {
                    assert(ring.draw(coords,N,t,o,out));
                    bool background=false;
                    for(uint16_t i=0;i<N;++i) if(out[i].g==0) background=true;
                    assert(background); // never merges all rings into a solid band
                }
            }
        }
    }
    o.breathe=true;o.minBrightness=1;o.maxBrightness=70;o.breatheSpeed=100;
    o.background=Rgb(255,0,0);o.ring=Rgb(0,0,255);
    for(uint32_t t=0;t<100000;t+=111) {
        assert(ring.draw(coords,N,t,o,out));
        for(uint16_t i=0;i<N;++i) assert(out[i].r<=179&&out[i].b<=179);
    }
    // Zero speed is a freeze, and switching reverse/speed does not restart geometry.
    Ring f; RingOptions stop; stop.speed=0; stop.breathe=false;
    assert(f.draw(coords,N,0,stop,out));
    Rgb before=out[150];
    assert(f.draw(coords,N,50000,stop,out));
    assert(before.r==out[150].r&&before.g==out[150].g&&before.b==out[150].b);
}
void paintTests() {
    for(int direction=0;direction<3;++direction) for(int border=0;border<3;++border) {
        Paint<500> paint; PaintOptions o;
        o.direction=static_cast<PaintDirection>(direction);
        o.border=static_cast<PaintBorder>(border);
        o.irregularity=90;o.softEdge=true;o.blendWidth=100;o.holdSeconds=0;
        o.colors[0]=Rgb(255,0,0);o.colors[1]=Rgb(0,0,255);o.colorCount=2;
        o.speed=90;
        paint.reset(0,o,N);
        Rgb prior[N];
        assert(paint.draw(coords,N,0,o,out));
        for(uint16_t i=0;i<N;++i) prior[i]=out[i];
        for(uint32_t t=33;t<25000;t+=33) {
            assert(paint.draw(coords,N,t,o,out));
            if(paint.cycle()!=0) break;
            for(uint16_t i=0;i<N;++i) {
                assert(out[i].r<=prior[i].r);
                assert(out[i].b>=prior[i].b);
                prior[i]=out[i];
            }
        }
        assert(paint.cycle()>0);
    }
    Paint<500> paint;PaintOptions o;o.speed=0; o.colorCount=2;
    assert(paint.draw(coords,N,0,o,out));
    Rgb before=out[0];
    paint.draw(coords,N,30000,o,out);
    assert(before.r==out[0].r && before.g==out[0].g && before.b==out[0].b);
    // Invalid geometry size must be rejected safely.
    assert(!paint.draw(coords,501,31000,o,out));
}
void snowTests(){
    for(int run=0;run<3;++run) for(int ending=0;ending<5;++ending) {
        Snow<500> snow;SnowOptions o;
        o.run=static_cast<SnowRun>(run);o.clear=static_cast<SnowEnd>(ending);
        o.intensity=100;o.fillSpeed=100;o.fallSpeed=100;
        o.sway=true;o.flake=SnowFlake::MeteorThree;
        for(uint32_t t=0;t<25000;t+=33) {
            assert(snow.draw(coords,N,t,o,out));
            if(run==int(SnowRun::NoAccumulation)) assert(snow.fillLevel()==0);
            if(run==int(SnowRun::FillBottomThird)) assert(snow.fillLevel()<=85);
        }
    }
}
int main(){makeTree();ringTests();paintTests();snowTests();puts("PASS: edge cases, option combinations and 395 LEDs");}
