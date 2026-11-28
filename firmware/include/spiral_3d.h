#pragma once
// 3D helix projection for LumaFir. All animation is calculated on the ESP8266.
// Hot path: no allocations, no trigonometry. Physical LED order is ignored.
#include <stdint.h>
#include <math.h>
#include "gyvertwink_three_effects.h"

namespace gt_spiral {
using gt_three::Rgb;
struct Options {
    Rgb first = Rgb(255,255,255);
    Rgb second = Rgb(255,0,0);
    Rgb background = Rgb(0,0,0);
    Rgb colors[8] = {Rgb(255,255,255),Rgb(255,0,0),Rgb(30,130,255),Rgb(255,220,0)};
    uint8_t colorCount = 4;
    uint8_t mode = 3;             // 0=snake, 1=full helix, 2=opposing, 3=double paint
    uint8_t finish = 4;           // 0=stop/restart,1=rotate/restart,2=unwind,3=forever,4=repaint
    uint8_t turns = 5;            // 1..15
    uint8_t width = 35;           // 1..100 percent of half-circle
    uint8_t widthSecond = 35;     // independent opposite ribbon width
    uint8_t length = 25;          // 1..100 percent tree height
    uint8_t lengthSecond = 25;    // independent opposite moving segment
    uint8_t count = 1;            // 1..5 parallel turns
    uint8_t speed = 50;           // inherited from EffectSettings
    uint8_t speedSecond = 50;
    uint8_t rotationSpeed = 25;
    uint8_t holdSeconds = 15;     // 0..30
    uint8_t phaseOffset = 50;     // 0..100
    uint8_t collision = 0;        // 0 pass,1 bounce,2 fireworks,3 random
    uint8_t sparkCount = 12;      // 0..40
    uint8_t sparkDuration = 50;   // 1..100
    bool smooth = true;
    bool stepMotion = false;      // discrete or smoothly interpolated movement
    bool rainbow = false;         // continuous palette gradient on moving ribbons
    bool trail = false;
    bool secondEnabled = true;
    bool synchronous = true;
    bool symmetric = true;
    bool topIsLowY = true;
    bool reverseRotation = false;
    bool reverseDirection = false; // inherited from EffectSettings
    bool autoColors = true;
};
inline uint16_t distance(uint16_t a,uint16_t b) {
    const uint16_t d=uint16_t(a-b);
    return d<32768U?d:uint16_t(0U-d);
}
inline uint8_t scaled(uint8_t v,uint8_t amount) { return uint8_t(uint16_t(v)*amount/255U); }
inline Rgb fade(Rgb v,uint8_t amount) {
    return Rgb(scaled(v.r,amount),scaled(v.g,amount),scaled(v.b,amount));
}
inline uint32_t duration(uint8_t speed) {
    return gt_three::sweepDuration(speed?speed:1,45000,2200);
}
inline uint8_t opacity(uint16_t gap,uint16_t width,bool soft) {
    if(gap>=width)return 0;
    if(!soft)return 255;
    const uint16_t feather=width/2U?width/2U:1U;
    if(gap<=width-feather)return 255;
    return uint8_t(uint32_t(width-gap)*255U/feather);
}
inline Rgb autoColor(uint8_t index) {
    static const Rgb palette[8]={
        Rgb(255,255,255),Rgb(255,0,0),Rgb(24,120,255),Rgb(255,220,0),
        Rgb(0,230,80),Rgb(205,40,255),Rgb(255,95,10),Rgb(0,225,230)
    };
    return palette[index%8];
}
template<uint16_t Count>
class Renderer {
    uint16_t angles_[Count]={};
    uint8_t heights_[Count]={};
    bool initialized_=false;
    uint32_t start_=0;
public:
    void invalidate(){initialized_=false;}
    template<typename Point>
    bool reset(const Point* p,uint16_t n,uint32_t now){
        initialized_=false;
        if(!p||n!=Count)return false;
        uint8_t minY=255,maxY=0,minX=255,maxX=0,minZ=255,maxZ=0;
        for(uint16_t i=0;i<Count;i++){
            if(p[i].y<minY)minY=p[i].y;
            if(p[i].y>maxY)maxY=p[i].y;
            if(p[i].x<minX)minX=p[i].x;
            if(p[i].x>maxX)maxX=p[i].x;
            if(p[i].z<minZ)minZ=p[i].z;
            if(p[i].z>maxZ)maxZ=p[i].z;
        }
        if(maxY-minY<8||maxX-minX<8||maxZ-minZ<8)return false;
        const float cx=(float(minX)+maxX)*0.5f;
        const float cz=(float(minZ)+maxZ)*0.5f;
        for(uint16_t i=0;i<Count;i++){
            const float a=atan2f(float(p[i].z)-cz,float(p[i].x)-cx);
            const float scaledAngle=(a+3.141592653589793f)*10430.37835047045f;
            angles_[i]=uint16_t(uint32_t(scaledAngle)&65535U);
            heights_[i]=uint8_t(uint32_t(p[i].y-minY)*255U/(maxY-minY));
        }
        start_=now;
        initialized_=true;
        return true;
    }
    template<typename Point>
    bool draw(const Point* p,uint16_t n,uint32_t now,const Options& opt,Rgb* out){
        if(!initialized_||!p||n!=Count||!out)return false;
        const uint32_t elapsed=now-start_;
        const uint32_t travel=duration(opt.speed);
        const uint32_t travelB=duration(opt.synchronous?opt.speed:opt.speedSecond);
        const uint32_t hold=uint32_t(opt.holdSeconds)*1000U;
        const uint32_t runTime=travel>travelB?travel:travelB;
        const uint32_t loopTime=runTime+hold+(opt.finish==2?runTime:0U);
        const uint32_t cycle=opt.finish==3?0U:elapsed/loopTime;
        const uint32_t local=opt.finish==3?elapsed:elapsed%loopTime;
        const uint32_t advance=local<runTime?local:runTime;
        uint8_t progressA=uint8_t((uint64_t(advance)*255U/travel)>255U?255U:uint64_t(advance)*255U/travel);
        uint8_t progressB=uint8_t((uint64_t(advance)*255U/travelB)>255U?255U:uint64_t(advance)*255U/travelB);
        if(opt.stepMotion){
            progressA=uint8_t(progressA/5U*5U);
            progressB=uint8_t(progressB/5U*5U);
        }
        const bool unwinding=opt.finish==2 && local>=runTime+hold;
        const uint8_t reverseProgress=unwinding?uint8_t(255U-uint64_t(local-runTime-hold)*255U/runTime):255U;
        // Keep repaint boundaries spatially stable until the next wave reaches an LED.
        uint32_t rotTime=0;
        if(opt.finish==4) rotTime=cycle*hold+(local>=runTime?local-runTime:0U);
        else if(opt.finish==3) rotTime=local>=runTime?local-runTime:0U;
        else if(opt.finish!=0 && (local>=runTime || opt.mode==1))
            rotTime=local>=runTime?local-runTime:local;
        const uint16_t shift=uint16_t(uint64_t(rotTime)*65536UL/duration(opt.rotationSpeed));
        const uint16_t position=opt.stepMotion?uint16_t(shift&0xfe00U):shift;
        const uint16_t rotation=opt.reverseRotation?uint16_t(0U-position):position;
        const uint8_t turns=opt.turns?opt.turns:1;
        const uint8_t count=opt.count?opt.count:1;
        const uint16_t width=uint16_t(350U+uint32_t(opt.width)*165U);
        const uint16_t offset=opt.symmetric?32768U:uint16_t(uint32_t(opt.phaseOffset)*65535U/100U);
        const uint8_t paletteSize=opt.colorCount>=2&&opt.colorCount<=8?opt.colorCount:2;
        auto pairColor=[&](uint32_t step,bool second)->Rgb{
            if(!opt.autoColors) {
                if(opt.finish!=4)return second?opt.second:opt.first;
                return opt.colors[(uint32_t(step)*2U+(second?1U:0U))%paletteSize];
            }
            if(step==0)return second?opt.second:opt.first;
            return autoColor(uint8_t(step*2U+(second?1U:0U)));
        };
        const Rgb first=pairColor(cycle,false), second=pairColor(cycle,true);
        const Rgb oldFirst=cycle?pairColor(cycle-1U,false):opt.background;
        const Rgb oldSecond=cycle?pairColor(cycle-1U,true):opt.background;
        const uint8_t action=opt.collision==3?uint8_t(gt_three::hash32(cycle+123U)%3U):opt.collision;
        const bool collide=opt.mode==2 && opt.secondEnabled && action!=0;
        const uint8_t headA=opt.reverseDirection?uint8_t(255U-progressA):progressA;
        const uint8_t headB=opt.reverseDirection?progressB:uint8_t(255U-progressB);
        const bool bounce=collide && action==1;
        const uint8_t cappedHeadA=bounce && progressA>127 ?
            (opt.reverseDirection?uint8_t(progressA):uint8_t(255U-progressA)) : headA;
        const uint8_t cappedHeadB=bounce && progressB>127 ?
            (opt.reverseDirection?uint8_t(255U-progressB):uint8_t(progressB)) : headB;
        const uint32_t contact=travel/2U;
        const uint32_t boomLength=100U+uint32_t(opt.sparkDuration)*35U;
        const uint32_t sinceContact=local>contact?local-contact:0U;
        const bool explosion=collide && action==2 && local>=contact && sinceContact<boomLength;
        const uint16_t burstProgress=uint16_t(uint64_t(sinceContact)*12000UL/boomLength);
        for(uint16_t i=0;i<Count;i++){
            const uint8_t h=opt.topIsLowY?heights_[i]:uint8_t(255U-heights_[i]);
            const uint16_t base=uint16_t(angles_[i]-uint32_t(h)*turns*65536UL/255UL-rotation);
            uint16_t d1=32767,d2=32767;
            for(uint8_t k=0;k<count;k++){
                const uint16_t phase=uint16_t(uint32_t(k)*65536UL/count);
                const uint16_t a=distance(base,phase);
                const uint16_t b=distance(base,uint16_t(phase+offset));
                if(a<d1)d1=a;
                if(b<d2)d2=b;
            }
            const bool secondActive=opt.mode!=0 && opt.secondEnabled;
            const bool nearFirst=!secondActive || d1<=d2;
            const uint16_t usedWidth=nearFirst?width:uint16_t(350U+uint32_t(opt.widthSecond)*165U);
            const uint8_t light=opacity(nearFirst?d1:d2,usedWidth,opt.smooth);
            const uint8_t rainbowPhase=uint8_t(uint32_t(h)+elapsed/45U);
            const uint8_t shade=uint8_t((rainbowPhase&31U)*8U);
            const Rgb rainbowA=gt_three::mix(autoColor(rainbowPhase>>5),
                autoColor(uint8_t((rainbowPhase>>5)+1U)),shade);
            const Rgb rainbowB=gt_three::mix(autoColor(uint8_t((rainbowPhase>>5)+4U)),
                autoColor(uint8_t((rainbowPhase>>5)+5U)),shade);
            const Rgb primary=opt.rainbow&&opt.mode!=3?rainbowA:first;
            const Rgb opposite=opt.rainbow&&opt.mode!=3?rainbowB:second;
            Rgb color=opt.background;
            if(opt.mode==3){
                const bool paintedA=opt.reverseDirection?h>=uint8_t(255U-progressA):h<=progressA;
                const bool paintedB=opt.reverseDirection?h<=progressB:h>=uint8_t(255U-progressB);
                bool painted=nearFirst?paintedA:paintedB;
                if(unwinding)painted=painted&&(opt.reverseDirection?h>=uint8_t(255U-reverseProgress):h<=reverseProgress);
                color=painted?(nearFirst?first:second):(nearFirst?oldFirst:oldSecond);
                if(unwinding&&!painted)color=opt.background;
                // On repaint, the old complete pattern remains until its LED is replaced.
            } else if(opt.mode==1){
                color=light?(nearFirst?fade(primary,light):fade(opposite,light)):opt.background;
            } else {
                const uint16_t axial=uint16_t(nearFirst?opt.length:opt.lengthSecond)*255U/100U;
                const uint8_t front=nearFirst?cappedHeadA:cappedHeadB;
                const uint16_t distH=h>front?h-front:front-h;
                const bool active=distH<=axial && (nearFirst||opt.secondEnabled);
                if(active&&light){
                    uint8_t amount=light;
                    if(opt.smooth&&axial)amount=uint8_t(uint16_t(light)*(axial-distH)/axial);
                    color=fade(nearFirst?primary:opposite,amount);
                } else if(opt.trail && light) {
                    const bool behind=nearFirst
                      ? (opt.reverseDirection?h>=cappedHeadA:h<=cappedHeadA)
                      : (opt.reverseDirection?h<=cappedHeadB:h>=cappedHeadB);
                    if(behind)color=fade(nearFirst?primary:opposite,uint8_t(light/4U));
                }
            }
            if(explosion){
                const uint32_t hash=gt_three::hash32(uint32_t(i)*15485863U+cycle*13U);
                const uint16_t radial=uint16_t((h>127?h-127:127-h))*110U+(distance(angles_[i],0)/18U);
                if(radial>=burstProgress && radial<burstProgress+3500U &&
                   (hash&255U)<uint32_t(opt.sparkCount)*6U){
                    const uint8_t intensity=uint8_t(255U-uint64_t(sinceContact)*230UL/boomLength);
                    color=fade(autoColor(uint8_t(hash>>16)),intensity);
                }
            }
            out[i]=color;
        }
        return true;
    }
};
} // namespace gt_spiral
