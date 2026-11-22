#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include "gyvertwink_three_effects.h"

using namespace gt_three;
struct XYZ { uint8_t x, y, z; };
constexpr uint16_t count=395;
static XYZ points[count];
static Rgb out[count];

static bool isBlack(Rgb x) { return !(x.r || x.g || x.b); }

static void speeds() {
    Ring hard, soft;
    RingOptions options;
    options.speed=100;
    hard.reset(0); soft.reset(0);
    for (uint32_t t=0; t<600; t+=33) {
        options.softEdge=false;
        assert(hard.draw(points,count,t,options,out));
        options.softEdge=true;
        assert(soft.draw(points,count,t,options,out));
        assert(hard.phase()==soft.phase());
    }
    options.softEdge=false;
    assert(hard.draw(points,count,600,options,out));
    assert(uint32_t(0-hard.phase())<25); // one 600 ms cycle, even with irregular frame time
    options.speed=0;
    const auto phase=hard.phase();
    assert(hard.draw(points,count,2000,options,out) && hard.phase()==phase);
    assert(sweepDuration(1,30000,600)>29000);
    assert(sweepDuration(100,30000,600)==600);

    Paint<count> paint;
    PaintOptions p;
    p.speed=100;
    p.holdSeconds=600;
    assert(paint.draw(points,count,0,p,out));
    for (uint32_t t=33; t<500;t+=33) {
        paint.draw(points,count,t,p,out);
        assert(!paint.holding());
    }
    paint.draw(points,count,511,p,out);
    assert(paint.holding());
    assert(sweepDuration(1,25000,500)>24000);
    printf("395 LED map: ring cycle 600 ms at 100%% in both edge modes, paint completes by 511 ms at 100%%\n");

    p.speed=25;
    p.border=PaintBorder::Irregular;
    p.irregularity=100;
    p.colors[0]=Rgb(0,0,0);
    p.colors[1]=Rgb(255,255,255);
    paint.reset(0,p,count);
    uint8_t prior[count]={};
    uint16_t individual=0;
    for (uint32_t t=0; t<=6500; t+=33) {
        assert(paint.draw(points,count,t,p,out));
        for (uint16_t i=0;i<count;++i) {
            assert(out[i].r>=prior[i]);
            if (prior[i]==0 && out[i].r && out[i].r<255) ++individual;
            prior[i]=out[i].r;
        }
        if (t==990) {
            p.speed=0;
            assert(paint.draw(points,count,1990,p,out));
            for (uint16_t i=0;i<count;++i) assert(out[i].r==prior[i]);
            p.speed=25;
            break;
        }
    }
    assert(individual>0);
    // LEDs at one height with closely spaced horizontal coordinates do
    // not all cross the irregular edge together.
    XYZ aligned[18];
    for (uint8_t i=0;i<18;++i) aligned[i]={uint8_t(100+i),128,uint8_t(118+i)};
    aligned[0].y=0; aligned[17].y=255;
    Paint<18> equalHeight;
    uint16_t reached[18]={};
    for (uint16_t t=0; t<6500; t+=33) {
        equalHeight.draw(aligned,18,t,p,out);
        for (uint8_t i=1;i<17;++i) if (!reached[i] && out[i].r>=128) reached[i]=t;
    }
    unsigned distinct=0;
    for (uint8_t i=1;i<17;++i) {
        bool seen=false;
        for (uint8_t j=1;j<i;++j) seen|=reached[i]==reached[j];
        if (!seen && reached[i]) ++distinct;
    }
    assert(distinct>=8);

    p.colorMode=PaintColors::RandomRGB;
    p.contrastEncoded=101;
    p.speed=100;
    p.holdSeconds=0;
    Paint<count> random;
    random.draw(points,count,0,p,out);
    Rgb previous=out[0];
    for (uint32_t t=600; t<=60000; t+=600) {
        random.draw(points,count,t,p,out);
        assert(random.holding());
        assert(colorDistance(previous,out[0])>=140000);
        previous=out[0];
    }
}

static void snow() {
    uint8_t maxY=0,minY=255;
    assert(scanY(points,count,minY,maxY));
    Snow<count,24,12> flakes;
    SnowOptions o;
    o.run=SnowRun::NoAccumulation; o.intensity=100; o.sway=true;
    assert(flakes.draw(points,count,0,o,out));
    bool started=false;
    for (uint16_t i=0;i<count;++i) {
        if (!isBlack(out[i])) {
            assert(normalizedY(points[i].y,minY,maxY,true)<=12);
            started=true;
        }
    }
    assert(started);
    bool staggered=false;
    for (uint32_t t=33;t<5000;t+=33) {
        flakes.draw(points,count,t,o,out);
        uint8_t low=255,high=0;
        for (uint16_t i=0;i<count;++i) {
            assert(flakes.deposited(i)==0);
            if (isBlack(out[i])) continue;
            const auto y=normalizedY(points[i].y,minY,maxY,true);
            if (y<low) low=y;
            if (y>high) high=y;
        }
        if (int(high)-low>100) staggered=true;
    }
    assert(staggered);

    for (const auto color : {Rgb(255,0,0),Rgb(0,255,0),Rgb(0,0,255),Rgb(255,255,255)}) {
        Snow<count,1,12> one;
        o.run=SnowRun::FillTree; o.clear=SnowEnd::GlobalFade; o.flake=SnowFlake::MeteorThree;
        o.falling=Rgb(255,0,255);
        o.accumulated=color; o.fallSpeed=100; o.fillSpeed=45; o.clearSpeed=100;
        uint8_t prior[count]={};
        unsigned deposits=0;
        for (uint32_t t=0;t<90000;t+=33) {
            one.draw(points,count,t,o,out);
            uint16_t changed=0;
            for (uint16_t i=0;i<count;++i) {
                const auto depth=one.deposited(i);
                if (depth!=prior[i]) {
                    ++changed;
                    assert(!prior[i] && depth==255);
                    prior[i]=depth;
                    ++deposits;
                }
                if (depth) {
                    const auto expected=dim(color,depth);
                    assert(out[i].r==expected.r && out[i].g==expected.g && out[i].b==expected.b);
                }
            }
            assert(changed<=1); // the head alone contributes one local landing
            if (deposits>=12) break;
        }
        assert(deposits==12);
    }

    for (auto run : {SnowRun::FillTree,SnowRun::FillBottomThird}) {
        Snow<count,24,12> effect;
        o.run=run;
        o.falling=Rgb(0,0,255); o.accumulated=Rgb(255,0,0);
        o.clear=SnowEnd::GlobalFade; o.fillSpeed=100; o.intensity=100;
        bool clearing=false, movesDuring=false, reappears=false;
        unsigned afterClear=0;
        for (uint32_t t=0;t<360000;t+=33) {
            effect.draw(points,count,t,o,out);
            bool containsFlake=false;
            for (uint16_t i=0;i<count;++i) {
                containsFlake|=out[i].b>0;
                if (run==SnowRun::FillBottomThird && effect.deposited(i))
                    assert(normalizedY(points[i].y,minY,maxY,true)>=170);
            }
            if (effect.clearing()) {
                clearing=true; movesDuring|=containsFlake;
                if (run==SnowRun::FillTree) assert(!containsFlake);
            } else if (clearing) {
                reappears|=containsFlake;
                if (reappears || ++afterClear==2) break;
            }
        }
        assert(clearing && reappears);
        assert(movesDuring==(run==SnowRun::FillBottomThird));
    }
}

int main(int argc,char** argv) {
    static_assert(sizeof(XYZ)==3,"Packed coordinates");
    assert(argc==2);
    auto input=fopen(argv[1],"rb");
    assert(input && fread(points,sizeof(XYZ),count,input)==count);
    fclose(input);
    const auto begin=std::chrono::steady_clock::now();
    speeds();
    snow();
    printf("PASS: 395 mapped LEDs, independent paint, RGB contrast, staggered snow, exact landings and clearing (%lld ms host)\n",
        (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-begin).count());
}
