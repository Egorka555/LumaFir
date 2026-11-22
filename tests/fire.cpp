#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include "fire_render.h"

using namespace gt_fire;
using gt_three::Rgb;

struct Point { uint8_t x,y,z; };
constexpr uint16_t count=395;
static Point points[count];
static Rgb frame[count], other[count];

static bool dark(Rgb color) { return !(color.r || color.g || color.b); }

static void testSparks() {
    static_assert(sparkCount(100)==4 && sparkCount(1)==0 && sparkCount(11)==10,
                  "Legacy Fire settings and the full spark range");
    Options options;
    options.height=1;
    options.intensity=100;
    options.flicker=0;
    Fire<count> fire;
    assert(fire.reset(points,0));
    uint8_t largest=0, topGlow=0, upperPeak=0;
    bool startedAtBase=false, rose=false;
    for (uint32_t now=0; now<9000; now+=33) {
        fire.draw(now,50,options,frame,WarmPalette{},maxSparks);
        uint8_t high=0;
        for (uint16_t i=0; i<count; ++i) {
            if (points[i].y>=210 && !dark(frame[i])) startedAtBase=true;
            if (points[i].y>=205 || dark(frame[i])) continue;
            ++high;
            if (points[i].y<=25) {
                rose=true;
                if (frame[i].r>topGlow) topGlow=frame[i].r;
            } else if (frame[i].r>upperPeak) upperPeak=frame[i].r;
        }
        if (high>largest) largest=high;
        assert(high<=maxSparks);
    }
    assert(startedAtBase && rose && largest>1 && topGlow<upperPeak);
    Fire<count> single;
    assert(single.reset(points,0));
    bool crossed=false, faded=false;
    for (uint32_t now=0; now<6000; now+=33) {
        single.draw(now,50,options,frame,WarmPalette{},1);
        bool visible=false;
        for (uint16_t i=0; i<count; ++i) if (points[i].y<205 && !dark(frame[i])) visible=true;
        if (!visible && crossed) { faded=true; break; }
        crossed|=visible;
    }
    assert(crossed && faded);
    fire.draw(9030,0,options,frame,WarmPalette{},maxSparks);
    fire.draw(12000,0,options,other,WarmPalette{},maxSparks);
    assert(!memcmp(frame,other,sizeof(frame)));
    fire.draw(12000,0,options,other,WarmPalette{},0);
    for (uint16_t i=0; i<count; ++i) if (points[i].y<205) assert(dark(other[i]));
    options.intensity=0;
    fire.draw(12033,50,options,other,WarmPalette{},maxSparks);
    for (auto color : other) assert(dark(color));
    puts("PASS: independent sparks rise across the real map, fade at the crown, freeze and turn off");
}

int main(int argc,char** argv) {
    assert(argc==2 && sizeof(Point)==3);
    auto input=fopen(argv[1],"rb");
    assert(input && fread(points,sizeof(Point),count,input)==count && fgetc(input)==EOF);
    fclose(input);
    testSparks();
    Options o;
    Fire<count> fine, coarse;
    assert(fine.reset(points,0) && coarse.reset(points,0));
    for (uint32_t t=0;t<=1980;t+=33) fine.draw(t,68,o,frame,WarmPalette{});
    coarse.draw(1980,68,o,other,WarmPalette{});
    assert(!memcmp(frame,other,sizeof(frame))); // movement follows time, rather than frame count
    fine.draw(2600,0,o,frame,WarmPalette{});
    fine.draw(3900,0,o,other,WarmPalette{});
    assert(!memcmp(frame,other,sizeof(frame)));

    uint32_t base=0, warm=0, dimRed=0, top=0, separated=0;
    unsigned largestMeanDelta=0;
    for (uint32_t t=3933;t<12000;t+=33) {
        memcpy(other,frame,sizeof(frame));
        fine.draw(t,80,o,frame,WarmPalette{});
        unsigned delta=0;
        for (uint16_t i=0;i<count;++i) {
            const auto color=frame[i];
            if (points[i].y>230) {
                ++base;
                if (color.r>140 && color.g>=65 && color.r>color.g) ++warm;
            }
            if (points[i].y<50) {
                assert(dark(color));
                ++top;
            }
            if (points[i].y>=130 && points[i].y<185 && color.r>32 && color.g<color.r/3) ++dimRed;
            delta+=unsigned(abs(int(color.r)-other[i].r));
        }
        if (delta/count>largestMeanDelta) largestMeanDelta=delta/count;
        for (uint16_t i=0;i<count;++i) for (uint16_t j=i+1;j<count;++j) {
            if (points[i].y!=points[j].y || abs(int(points[i].x)-points[j].x)<70 ||
                points[i].y<120 || points[i].y>205) continue;
            if (dark(frame[i]) != dark(frame[j])) ++separated;
        }
    }
    assert(base && warm*100UL>base*80UL && top && dimRed && separated);
    assert(largestMeanDelta>0 && largestMeanDelta<25);

    o.height=10;
    fine.draw(12100,0,o,other,WarmPalette{});
    unsigned lowLit=0;
    for (auto color : other) lowLit+=!dark(color);
    o.height=100;
    fine.draw(12100,0,o,frame,WarmPalette{});
    unsigned highLit=0;
    for (auto color : frame) highLit+=!dark(color);
    assert(lowLit>0 && highLit>lowLit*2);
    o.flicker=0;
    fine.draw(12100,0,o,other,WarmPalette{});
    assert(memcmp(frame,other,sizeof(frame)));
    const auto custom=[](uint8_t) { return Rgb(0,0,255); };
    fine.draw(12100,0,o,other,custom);
    for (auto color : other) assert(color.r==0 && color.g==0);
    o.intensity=0;
    fine.draw(12100,0,o,other,custom);
    for (auto color : other) assert(dark(color));

    o.intensity=100; o.flicker=100;
    unsigned peak=0;
    constexpr unsigned frames=3000;
    const auto start=std::chrono::steady_clock::now();
    for (unsigned i=0;i<frames;++i) {
        fine.draw(12100+i*33,100,o,frame,WarmPalette{});
        peak+=frame[i%count].r;
    }
    assert(peak);
    const auto us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
    printf("PASS: 395 real LEDs, warm base, upward fade, independent sides, time, controls, palette; host %.3f ms/frame\n",
           double(us)/1000.0/frames);
}
