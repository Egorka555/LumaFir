#include <cassert>
#include <cmath>
#include <cstdio>
#include "moving_effects.h"
#include "snake.h"
#include "spatial_spiral.h"

namespace {
struct Point { uint8_t x,y,z; };
constexpr uint16_t count=395;
Point points[count];
gt_three::Rgb pixels[count];
struct Palette {
    gt_three::Rgb operator()(uint8_t index) const { return gt_moving::cycleColor(index/37); }
};
unsigned lit() {
    unsigned result=0;
    for(const auto& pixel:pixels)if(pixel.r || pixel.g || pixel.b)++result;
    return result;
}
void tree() {
    for(uint16_t i=0;i<count;++i) {
        const float angle=i*2.39996323f;
        const float height=float(i)/(count-1);
        const float radius=15+75*height;
        points[i]={uint8_t(125+radius*std::cos(angle)),uint8_t(15+height*220),uint8_t(125+radius*std::sin(angle))};
    }
}
void motionScenarios() {
    for(uint8_t interaction=0;interaction<4;++interaction) {
        gt_moving::Motion motion;
        gt_moving::MotionSpec options;
        options.period=100;
        options.speed[0]=20;
        options.speed[1]=35;
        options.interaction=interaction;
        options.randomMask=4; // Random mode must obey the enabled interactions.
        options.explosion.durationMs=300;
        options.explosion.pauseMs=100;
        unsigned events=0;
        motion.reset(options,0);
        for(uint32_t now=20;now<=60000;now+=20) {
            motion.update(options,now,[&](uint8_t selected,float position,uint8_t,uint8_t,uint32_t) {
                assert(position>=0 && position<100);
                if(interaction==3)assert(selected==2);
                ++events;
            });
            for(uint8_t side=0;side<2;++side)assert(motion.position[side][0]>=0 && motion.position[side][0]<100);
        }
        assert(motion.meetings>5);
        if(interaction==0)assert(events==0 && motion.laps[0]>5);
        else assert(events>5);
        if(interaction>=2)assert(motion.explosions>5);
    }
    gt_moving::Motion multiple;
    gt_moving::MotionSpec options;
    options.count[0]=options.count[1]=5;
    options.speed[0]=395;
    options.speed[1]=311;
    options.interaction=1;
    multiple.reset(options,0xfffffff0UL);
    for(uint32_t step=1;step<=3000;++step)
        multiple.update(options,uint32_t(0xfffffff0UL+step*20U),[](uint8_t,float,uint8_t,uint8_t,uint32_t){});
    assert(multiple.meetings>100);

    gt_moving::Motion exact;
    gt_moving::MotionSpec pair;
    pair.period=100; pair.speed[0]=pair.speed[1]=50;
    pair.interaction=1;
    exact.reset(pair,0);
    unsigned bounces=0;
    for(uint32_t now=20;now<=1000;now+=20)exact.update(pair,now,
        [&](uint8_t selected,float contact,uint8_t,uint8_t,uint32_t) {
            assert(selected==1 && std::fabs(contact-49.5f)<0.01f); ++bounces;
        });
    assert(bounces==1 && exact.direction[0][0]==-1 && exact.direction[1][0]==1);
    assert(std::fabs(exact.position[0][0]-49.0f)<0.01f);
    assert(std::fabs(exact.position[1][0]-50.0f)<0.01f);
    pair.interaction=2; pair.explosion.durationMs=300; pair.explosion.pauseMs=100;
    exact.reset(pair,0);
    for(uint32_t now=20;now<=1000;now+=20)exact.update(pair,now,[](uint8_t,float,uint8_t,uint8_t,uint32_t){});
    assert(exact.paused);
    const float stopped=exact.position[0][0];
    const uint32_t stoppedClock=exact.motionMs;
    for(uint32_t now=1020;now<1400;now+=20) {
        exact.update(pair,now,[](uint8_t,float,uint8_t,uint8_t,uint32_t){});
        assert(exact.paused && exact.position[0][0]==stopped && exact.motionMs==stoppedClock);
    }
    exact.update(pair,1420,[](uint8_t,float,uint8_t,uint8_t,uint32_t){});
    assert(!exact.paused && exact.position[0][0]!=stopped);
    pair.explosion.pauseAll=false;
    exact.reset(pair,0);
    for(uint32_t now=20;now<=1100;now+=20)exact.update(pair,now,[](uint8_t,float,uint8_t,uint8_t,uint32_t){});
    assert(!exact.paused && exact.motionMs==1100 && exact.explosions==1);

    pair.interaction=3; pair.randomMask=7;
    unsigned chosen=0;
    exact.reset(pair,0);
    for(uint32_t now=20;now<=120000;now+=20) {
        const auto before=exact.meetings;
        unsigned emitted=0;
        exact.update(pair,now,[&](uint8_t action,float,uint8_t,uint8_t,uint32_t){chosen|=1U<<action;++emitted;});
        if(exact.meetings>before && !emitted)chosen|=1;
    }
    assert(chosen==7);
}
void cableScenarios() {
    gt_snake::Renderer<count> snake;
    gt_snake::Options options;
    options.length=1;
    options.speed=1;
    options.smooth=true;
    assert(snake.draw(points,false,0,options,pixels,Palette{}));
    assert(lit()==1 && pixels[0].r==255);
    assert(snake.draw(points,false,500,options,pixels,Palette{}));
    assert(pixels[0].r>100 && pixels[0].r<160);
    assert(pixels[1].r>100 && pixels[1].r<160);
    options.reverse=true;
    options.smooth=false;
    assert(snake.draw(points,false,600,options,pixels,Palette{}));
    assert(pixels[count-1].r==255);
    options.speed=395;
    options.length=20;
    for(uint32_t now=620;now<=20600;now+=20)assert(snake.draw(points,false,now,options,pixels,Palette{}));
    assert(snake.motion().laps[0]>=19);
    options.secondEnabled=true;
    options.interaction=2;
    options.explosion.spatial=true; // Explicit 1D fallback with no 3D map.
    options.explosion.durationMs=300;
    options.explosion.pauseMs=100;
    options.speedSecond=395;
    options.count=options.countSecond=5;
    for(uint32_t now=21000;now<40000;now+=20)assert(snake.draw(static_cast<const Point*>(nullptr),false,now,options,pixels,Palette{}));
    assert(snake.motion().explosions>1);
}
void spiralScenarios() {
    gt_spiral::Options options;
    options.mode=3;
    options.travelSpeed=options.travelSpeedSecond=100;
    options.width=options.widthSecond=100;
    options.background=gt_three::Rgb(10,20,30);
    options.backgroundBrightness=100;
    const uint8_t holds[]={0,5,10,30};
    for(uint8_t finish=0;finish<5;++finish)for(uint8_t hold:holds) {
        gt_spiral::Renderer<count> spiral;
        assert(spiral.reset(points,count,0));
        options.finish=finish;
        options.holdSeconds=hold;
        bool clear=false,unwind=false,repaint=false;
        const uint32_t end=3U*(2000U+uint32_t(hold)*1000U+options.clearMs);
        for(uint32_t now=0;now<end;now+=25) {
            assert(spiral.draw(points,count,now,options,pixels,Palette{}));
            if(spiral.stage()==gt_spiral::Stage::Clear){clear=true;assert(lit()==0);}
            if(spiral.stage()==gt_spiral::Stage::Unwind)unwind=true;
            if(spiral.stage()==gt_spiral::Stage::Repaint)repaint=true;
            if(finish==4 && now>1000)assert(lit()>0);
        }
        if(finish<3)assert(clear);
        if(finish==2)assert(unwind);
        if(finish==3)assert(!clear && spiral.stage()==gt_spiral::Stage::Forever);
        if(finish==4)assert(!clear && repaint && spiral.cycle()>=2);
    }
    for(uint8_t mode=0;mode<3;++mode) {
        gt_spiral::Renderer<count> spiral;
        assert(spiral.reset(points,count,0));
        options.mode=mode;
        options.interaction=2;
        options.explosion.durationMs=300;
        options.explosion.pauseMs=100;
        for(uint32_t now=0;now<30000;now+=20)
            assert(spiral.draw(points,count,now,options,pixels,Palette{}));
        if(mode==0)assert(spiral.motion().laps[0]>20);
        if(mode==2)assert(spiral.motion().explosions>5);
    }
    gt_spiral::Renderer<count> invalid;
    assert(!invalid.reset(static_cast<const Point*>(nullptr),count,0));
    Point flat[count];
    for(auto& point:flat)point={128,128,128};
    assert(!invalid.reset(flat,count,0));
}
}
int main() {
    tree();
    motionScenarios();
    cableScenarios();
    spiralScenarios();
    puts("PASS: cable subpixels, reverse, repeated laps, all interactions, bounded multiple collisions, clock wrap, 1D fallback, all Spiral completions over repeated cycles");
}
