#pragma once
// 3D helix projection for LumaFir. All animation is calculated on the ESP8266.
// Hot path: no allocations, no trigonometry. Physical LED order is ignored.
#include <stdint.h>
#include <math.h>
#include <string.h>
#include <stddef.h>
#include "gyvertwink_three_effects.h"

namespace gt_spiral {
using gt_three::Rgb;
struct OptionsV4 {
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

    uint8_t spacing = 0;        // 0 distributes ribbons evenly, otherwise percent of a revolution
    uint8_t crossing = 0;       // 0 nearest ribbon, 1 first, 2 second, 3 blend
    uint8_t contrast = 40;      // minimum RGB channel difference, percent
    uint8_t trailBrightness = 25;
    bool pauseOnCollision = true;
};
static_assert(offsetof(Options, spacing) == sizeof(OptionsV4), "Legacy spiral option prefix changed");
inline void migrateOptionsV4(const OptionsV4& source, Options& target) {
    memcpy(static_cast<void*>(&target), &source, sizeof(source));
}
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
inline uint8_t channelDifference(Rgb a, Rgb b) {
    const uint8_t r=a.r>b.r?a.r-b.r:b.r-a.r;
    const uint8_t g=a.g>b.g?a.g-b.g:b.g-a.g;
    const uint8_t blue=a.b>b.b?a.b-b.b:b.b-a.b;
    return r>g?(r>blue?r:blue):(g>blue?g:blue);
}
inline bool validColorCycle(const Options& options) {
    if(options.mode!=3 || options.finish!=4 || options.autoColors)return true;
    const uint8_t count=options.colorCount;
    if(count<4 || count>8 || count%2)return false;
    const uint8_t threshold=uint16_t(options.contrast)*255U/100U;
    for(uint8_t step=0;step<count;step+=2) {
        const Rgb a=options.colors[step], b=options.colors[(step+1)%count];
        const Rgb previousA=options.colors[(step+count-2)%count];
        const Rgb previousB=options.colors[(step+count-1)%count];
        if(channelDifference(a,b)<threshold || channelDifference(a,previousA)<threshold ||
           channelDifference(a,previousB)<threshold || channelDifference(b,previousA)<threshold ||
           channelDifference(b,previousB)<threshold)return false;
    }
    return true;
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
        const uint32_t contact=uint32_t(uint64_t(travel)*travelB/(travel+travelB));
        const uint32_t boomLength=100U+uint32_t(opt.sparkDuration)*35U;
        const uint32_t nominalCycle=(travel>travelB?travel:travelB)+uint32_t(opt.holdSeconds)*1000U+boomLength;
        const uint8_t action=opt.collision==3?uint8_t(gt_three::hash32(elapsed/nominalCycle+123U)%3U):opt.collision;
        const bool collide=opt.mode==2 && opt.secondEnabled && action!=0;
        const bool pauseBurst=collide && action==2 && opt.pauseOnCollision;
        const uint32_t hold=uint32_t(opt.holdSeconds)*1000U;
        const uint32_t runTime=travel>travelB?travel:travelB;
        const uint8_t finish=opt.mode==3?opt.finish:0;
        const uint32_t loopTime=runTime+hold+(finish==2?runTime:0U)+
            (opt.mode==2 && opt.secondEnabled && (opt.collision==3 || pauseBurst)?boomLength:0U);
        const uint32_t cycle=finish==3?0U:elapsed/loopTime;
        const uint32_t local=finish==3?elapsed:elapsed%loopTime;
        const uint32_t motion=pauseBurst && local>contact ?
            local-(local-contact<boomLength?local-contact:boomLength):local;
        const uint32_t advance=motion<runTime?motion:runTime;
        uint8_t progressA=uint8_t((uint64_t(advance)*255U/travel)>255U?255U:uint64_t(advance)*255U/travel);
        uint8_t progressB=uint8_t((uint64_t(advance)*255U/travelB)>255U?255U:uint64_t(advance)*255U/travelB);
        if(!opt.speed)progressA=0;
        if(!(opt.synchronous?opt.speed:opt.speedSecond))progressB=0;
        if(opt.stepMotion){
            progressA=uint8_t(progressA/5U*5U);
            progressB=uint8_t(progressB/5U*5U);
        }
        const bool unwinding=opt.finish==2 && local>=runTime+hold;
        const uint8_t reverseProgress=unwinding?uint8_t(255U-uint64_t(local-runTime-hold)*255U/runTime):255U;
        // Keep repaint boundaries spatially stable until the next wave reaches an LED.
        uint32_t rotTime=0;
        if(opt.mode==1) rotTime=elapsed;
        else if(finish==4) rotTime=cycle*hold+(local>=runTime?local-runTime:0U);
        else if(finish==3) rotTime=local>=runTime?local-runTime:0U;
        else if(finish!=0 && local>=runTime)
            rotTime=local>=runTime?local-runTime:local;
        const uint16_t shift=opt.rotationSpeed?uint16_t(uint64_t(rotTime)*65536UL/duration(opt.rotationSpeed)):0;
        const uint16_t position=opt.stepMotion?uint16_t(shift&0xfe00U):shift;
        const uint16_t rotation=opt.reverseRotation?uint16_t(0U-position):position;
        const uint8_t turns=opt.turns?opt.turns:1;
        const uint8_t count=opt.count?opt.count:1;
        const uint16_t width=uint16_t(350U+uint32_t(opt.width)*165U);
        const uint16_t offset=opt.symmetric?32768U:uint16_t(uint32_t(opt.phaseOffset)*65535U/100U);
        const uint8_t paletteSize=opt.colorCount>=2&&opt.colorCount<=8?opt.colorCount:2;
        auto pairColor=[&](uint32_t step,bool second)->Rgb{
            if(opt.mode!=3 || opt.finish!=4)return second?opt.second:opt.first;
            if(!opt.autoColors) {
                if(opt.finish!=4)return second?opt.second:opt.first;
                return opt.colors[(uint32_t(step)*2U+(second?1U:0U))%paletteSize];
            }
            if(step==0)return second?opt.second:opt.first;
            static const Rgb contrastColors[7]={Rgb(255,255,255),Rgb(255,0,0),Rgb(0,0,255),
                Rgb(255,255,0),Rgb(0,255,0),Rgb(255,0,255),Rgb(0,255,255)};
            return contrastColors[(step*2U+(second?1U:0U))%7U];
        };
        const Rgb first=pairColor(cycle,false), second=pairColor(cycle,true);
        const Rgb oldFirst=cycle?pairColor(cycle-1U,false):opt.background;
        const Rgb oldSecond=cycle?pairColor(cycle-1U,true):opt.background;
        const uint8_t headA=opt.reverseDirection?uint8_t(255U-progressA):progressA;
        const uint8_t headB=opt.reverseDirection?progressB:uint8_t(255U-progressB);
        const bool bounce=collide && action==1;
        const int32_t reflectedA=int32_t(uint64_t(contact)*510U/travel)-progressA;
        const int32_t reflectedB=int32_t(uint64_t(contact)*510U/travelB)-progressB;
        const uint8_t bounceA=uint8_t(reflectedA<0?0:reflectedA);
        const uint8_t bounceB=uint8_t(reflectedB<0?0:reflectedB);
        const uint8_t cappedHeadA=bounce && motion>contact ?
            (opt.reverseDirection?uint8_t(255U-bounceA):bounceA) : headA;
        const uint8_t cappedHeadB=bounce && motion>contact ?
            (opt.reverseDirection?bounceB:uint8_t(255U-bounceB)) : headB;
        const uint32_t sinceContact=local>contact?local-contact:0U;
        const bool explosion=collide && action==2 && local>=contact && sinceContact<boomLength;
        const uint16_t burstProgress=uint16_t(uint64_t(sinceContact)*12000UL/boomLength);
        for(uint16_t i=0;i<Count;i++){
            const uint8_t h=opt.topIsLowY?heights_[i]:uint8_t(255U-heights_[i]);
            const uint16_t base=uint16_t(angles_[i]-uint32_t(h)*turns*65536UL/255UL-rotation);
            uint16_t d1=32767,d2=32767;
            for(uint8_t k=0;k<count;k++){
                const uint16_t phase=opt.spacing?uint16_t(uint32_t(k)*65536UL*opt.spacing/100U):
                    uint16_t(uint32_t(k)*65536UL/count);
                const uint16_t a=distance(base,phase);
                const uint16_t b=distance(base,uint16_t(phase+offset));
                if(a<d1)d1=a;
                if(b<d2)d2=b;
            }
            const bool secondActive=opt.mode!=0 && opt.secondEnabled;
            const uint16_t gapA=h>cappedHeadA?h-cappedHeadA:cappedHeadA-h;
            const uint16_t gapB=h>cappedHeadB?h-cappedHeadB:cappedHeadB-h;
            const bool firstPresent=opt.mode!=2 || gapA<=uint16_t(opt.length)*255U/100U;
            const bool secondPresent=opt.mode!=2 || gapB<=uint16_t(opt.lengthSecond)*255U/100U;
            const bool overlap=secondActive && firstPresent && secondPresent && d1<width &&
                d2<uint16_t(350U+uint32_t(opt.widthSecond)*165U);
            const bool nearFirst=!secondActive || (firstPresent && !secondPresent) ||
                (firstPresent==secondPresent && ((overlap && opt.crossing==1) ||
                (!(overlap && opt.crossing==2) && d1<=d2)));
            const uint16_t usedWidth=nearFirst?width:uint16_t(350U+uint32_t(opt.widthSecond)*165U);
            const uint8_t light=opacity(nearFirst?d1:d2,usedWidth,opt.smooth);
            const uint8_t rainbowPhase=uint8_t(uint32_t(h)+elapsed/45U);
            const uint8_t shade=uint8_t((rainbowPhase&31U)*8U);
            const Rgb rainbowA=gt_three::mix(opt.colors[(rainbowPhase>>5)%paletteSize],
                opt.colors[((rainbowPhase>>5)+1U)%paletteSize],shade);
            const Rgb rainbowB=gt_three::mix(opt.colors[((rainbowPhase>>5)+paletteSize/2U)%paletteSize],
                opt.colors[((rainbowPhase>>5)+paletteSize/2U+1U)%paletteSize],shade);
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
                color=gt_three::mix(opt.background,color,light);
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
                    if(behind)color=fade(nearFirst?primary:opposite,uint8_t(uint16_t(light)*opt.trailBrightness/100U));
                }
            }
            if(overlap && opt.crossing==3 && opt.mode==1)
                color=gt_three::mix(fade(primary,opacity(d1,width,opt.smooth)),
                    fade(opposite,opacity(d2,uint16_t(350U+uint32_t(opt.widthSecond)*165U),opt.smooth)),128);
            if(overlap && opt.crossing==3 && opt.mode==3) {
                const bool a=opt.reverseDirection?h>=uint8_t(255U-progressA):h<=progressA;
                const bool b=opt.reverseDirection?h<=progressB:h>=uint8_t(255U-progressB);
                color=gt_three::mix(a?first:oldFirst,b?second:oldSecond,128);
                const uint8_t firstLight=opacity(d1,width,opt.smooth);
                const uint8_t secondLight=opacity(d2,uint16_t(350U+uint32_t(opt.widthSecond)*165U),opt.smooth);
                color=gt_three::mix(opt.background,color,firstLight>secondLight?firstLight:secondLight);
                if(unwinding && !(opt.reverseDirection?h>=uint8_t(255U-reverseProgress):h<=reverseProgress))
                    color=opt.background;
            }
            if(overlap && opt.crossing==3 && opt.mode==2) {
                const uint16_t gapA=h>cappedHeadA?h-cappedHeadA:cappedHeadA-h;
                const uint16_t gapB=h>cappedHeadB?h-cappedHeadB:cappedHeadB-h;
                if(gapA<=uint16_t(opt.length)*255U/100U && gapB<=uint16_t(opt.lengthSecond)*255U/100U)
                    color=gt_three::mix(fade(primary,opacity(d1,width,opt.smooth)),
                        fade(opposite,opacity(d2,uint16_t(350U+uint32_t(opt.widthSecond)*165U),opt.smooth)),128);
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
