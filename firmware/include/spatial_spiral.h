#pragma once

#include <string.h>
#include "moving_effects.h"
#include "legacy_spiral_options.h"

namespace gt_spiral {
using gt_three::Rgb;
struct Options {
    Rgb first = Rgb(255,255,255), second = Rgb(255,0,0), background = Rgb(0,0,0);
    Rgb colors[8] = {Rgb(255,255,255),Rgb(255,0,0),Rgb(0,0,255),Rgb(255,255,0)};
    uint16_t travelSpeed = 15; // percent of tree height per second
    uint16_t travelSpeedSecond = 15;
    uint16_t rotationRate = 30; // degrees per second
    uint16_t clearMs = 250;
    uint8_t colorCount = 4;
    uint8_t mode = 0, finish = 0, turns = 5;
    uint8_t width = 25, widthSecond = 25;
    uint8_t length = 20, lengthSecond = 20;
    uint8_t count = 1, countSecond = 1;
    uint8_t spacing = 0, spacingSecond = 0;
    uint8_t holdSeconds = 5, phaseOffset = 50;
    uint8_t interaction = 0, randomMask = 7, crossing = 0;
    uint8_t contrast = 40, trailBrightness = 25, backgroundBrightness = 0;
    bool fadingTail = false, fadingTailSecond = false;
    bool smooth = true, smoothSecond = true, stepMotion = false, rainbow = false, trail = false;
    bool secondEnabled = true, synchronous = true, symmetric = true, topIsLowY = true;
    bool reverseRotation = false, reverseDirection = false, autoColors = true;
    gt_moving::ExplosionOptions explosion;
};

inline uint8_t channelDifference(Rgb a, Rgb b) {
    const uint8_t r = a.r > b.r ? a.r-b.r : b.r-a.r;
    const uint8_t g = a.g > b.g ? a.g-b.g : b.g-a.g;
    const uint8_t blue = a.b > b.b ? a.b-b.b : b.b-a.b;
    return r > g ? (r > blue ? r : blue) : (g > blue ? g : blue);
}

inline uint8_t autoStart(const Options& options) {
    const uint8_t minimum = uint16_t(options.contrast)*255U/100U;
    for (uint8_t i = 0; i < 7; ++i) {
        const Rgb a = gt_moving::cycleColor(i), b = gt_moving::cycleColor(i+1);
        if (channelDifference(a,options.first) >= minimum && channelDifference(a,options.second) >= minimum &&
            channelDifference(b,options.first) >= minimum && channelDifference(b,options.second) >= minimum) return i;
    }
    return 255;
}

inline bool validColorCycle(const Options& options) {
    if (options.mode != 3 || options.finish != 4) return true;
    if (options.autoColors) return channelDifference(options.first,options.second) >= uint16_t(options.contrast)*255U/100U && autoStart(options) != 255;
    if (options.colorCount < 4 || options.colorCount > 8 || options.colorCount%2) return false;
    const uint8_t minimum = uint16_t(options.contrast)*255U/100U;
    for (uint8_t step = 0; step < options.colorCount; step += 2) {
        const Rgb a = options.colors[step], b = options.colors[step+1];
        const Rgb oldA = options.colors[(step+options.colorCount-2)%options.colorCount];
        const Rgb oldB = options.colors[(step+options.colorCount-1)%options.colorCount];
        if (channelDifference(a,b) < minimum || channelDifference(a,oldA) < minimum ||
            channelDifference(a,oldB) < minimum || channelDifference(b,oldA) < minimum || channelDifference(b,oldB) < minimum) return false;
    }
    return true;
}

inline uint16_t legacySpeed(uint8_t speed) {
    return speed ? uint16_t(100000UL/gt_three::sweepDuration(speed,45000,2200)) : 0;
}

inline void migrateOptionsV4(const OptionsV4& old, Options& value) {
    value.first = old.first; value.second = old.second; value.background = old.background;
    memcpy(value.colors,old.colors,sizeof(value.colors));
    value.colorCount = old.colorCount;
    value.mode = old.mode; value.finish = old.finish; value.turns = old.turns;
    value.width = old.width; value.widthSecond = old.widthSecond;
    value.length = old.length; value.lengthSecond = old.lengthSecond;
    value.count = value.countSecond = old.count;
    value.travelSpeed = legacySpeed(old.speed);
    value.travelSpeedSecond = legacySpeed(old.speedSecond);
    value.rotationRate = old.rotationSpeed ? uint16_t(360000UL/gt_three::sweepDuration(old.rotationSpeed,45000,2200)) : 0;
    value.holdSeconds = old.holdSeconds; value.phaseOffset = old.phaseOffset;
    value.interaction = old.collision; value.smooth = value.smoothSecond = old.smooth;
    value.stepMotion = old.stepMotion; value.rainbow = old.rainbow; value.trail = old.trail;
    value.secondEnabled = old.secondEnabled; value.synchronous = old.synchronous;
    value.symmetric = old.symmetric; value.topIsLowY = old.topIsLowY;
    value.reverseRotation = old.reverseRotation; value.reverseDirection = old.reverseDirection;
    value.autoColors = old.autoColors; value.explosion.sparks = old.sparkCount;
    value.explosion.durationMs = 100U+uint16_t(old.sparkDuration)*35U;
    value.backgroundBrightness = 100;
}

inline void migrateOptionsV5(const OptionsV5& old, Options& value) {
    OptionsV4 base;
    memcpy(static_cast<void*>(&base),&old,sizeof(base));
    migrateOptionsV4(base,value);
    value.spacing = value.spacingSecond = old.spacing;
    value.crossing = old.crossing; value.contrast = old.contrast;
    value.trailBrightness = old.trailBrightness;
    value.explosion.pauseAll = old.pauseOnCollision;
}

enum class Stage : uint8_t { Travel, Hold, Clear, Unwind, Forever, Repaint };
struct Frame {
    Stage stage = Stage::Travel;
    uint32_t cycle = 0, age = 0, rotationMs = 0;
    float first = 0, second = 0;
};

inline Frame timeline(uint32_t elapsed, const Options& options) {
    Frame frame;
    const uint32_t a = options.travelSpeed ? 100000UL/options.travelSpeed : 0x3fffffffUL;
    const uint16_t speedB = options.synchronous ? options.travelSpeed : options.travelSpeedSecond;
    const uint32_t b = options.secondEnabled ? (speedB ? 100000UL/speedB : 0x3fffffffUL) : a;
    const uint32_t build = a > b ? a : b;
    const uint32_t hold = uint32_t(options.holdSeconds)*1000U;
    if (options.finish == 3 && elapsed >= build) {
        frame.stage = Stage::Forever;
        frame.first = frame.second = 100;
        frame.rotationMs = elapsed-build;
        return frame;
    }
    const uint32_t clear = options.clearMs < 100 ? 100 : options.clearMs;
    const uint32_t period = build+hold+(options.finish == 2 ? build : 0)+(options.finish == 4 || options.finish == 3 ? 0 : clear);
    frame.cycle = options.finish == 3 ? 0 : elapsed/period;
    frame.age = options.finish == 3 ? elapsed : elapsed%period;
    if (frame.age < build) {
        frame.stage = options.finish == 4 && frame.cycle ? Stage::Repaint : Stage::Travel;
        frame.first = options.travelSpeed ? fminf(100.0f,frame.age*100.0f/a) : 0;
        frame.second = speedB ? fminf(100.0f,frame.age*100.0f/b) : 0;
        if (options.finish == 4) frame.rotationMs = frame.cycle*hold;
    } else if (frame.age < build+hold) {
        frame.stage = Stage::Hold;
        frame.first = frame.second = 100;
        if (options.finish) frame.rotationMs = (options.finish == 4 ? frame.cycle*hold : 0)+frame.age-build;
    } else if (options.finish == 2 && frame.age < build+hold+build) {
        frame.stage = Stage::Unwind;
        frame.first = fmaxf(0.0f,100.0f-(frame.age-build-hold)*100.0f/a);
        frame.second = fmaxf(0.0f,100.0f-(frame.age-build-hold)*100.0f/b);
        frame.rotationMs = hold;
    } else frame.stage = Stage::Clear;
    return frame;
}

inline uint16_t angularDistance(uint16_t a, uint16_t b) {
    const uint16_t gap = uint16_t(a-b);
    return gap < 32768U ? gap : uint16_t(0U-gap);
}

inline uint8_t ribbonLight(uint16_t gap, uint8_t width, bool smooth) {
    const uint16_t radius = 164U+uint16_t(width)*326U;
    if (gap >= radius) return 0;
    if (!smooth || gap < radius/2U) return 100;
    return uint32_t(radius-gap)*200U/radius;
}

template<typename Point>
bool validGeometry(const Point* points, uint16_t count) {
    if (!points || !count) return false;
    uint8_t lo[3] = {255,255,255}, hi[3] = {};
    for (uint16_t i = 0; i < count; ++i) {
        const uint8_t value[3] = {points[i].x, points[i].y, points[i].z};
        for (uint8_t axis = 0; axis < 3; ++axis) {
            if (value[axis] < lo[axis]) lo[axis] = value[axis];
            if (value[axis] > hi[axis]) hi[axis] = value[axis];
        }
    }
    return hi[0]-lo[0] >= 8 && hi[1]-lo[1] >= 8 && hi[2]-lo[2] >= 8;
}

template<uint16_t Count>
class Renderer {
    uint16_t angles_[Count] = {};
    uint8_t heights_[Count] = {};
    Options options_;
    gt_moving::Motion motion_;
    gt_moving::Burst<Count> burst_;
    gt_moving::ExplosionOptions burstOptions_;
    uint32_t started_ = 0;
    bool initialized_ = false;
    bool configured_ = false;
    Frame frame_;
public:
    void invalidate() { initialized_ = false; }
    Stage stage() const { return frame_.stage; }
    uint32_t cycle() const { return frame_.cycle; }
    const gt_moving::Motion& motion() const { return motion_; }

    template<typename Point>
    bool reset(const Point* points, uint16_t count, uint32_t now) {
        initialized_ = false;
        configured_ = false;
        if (!points || count != Count) return false;
        uint8_t minX=255,minY=255,minZ=255,maxX=0,maxY=0,maxZ=0;
        for (uint16_t i=0;i<Count;++i) {
            if(points[i].x<minX)minX=points[i].x;
            if(points[i].x>maxX)maxX=points[i].x;
            if(points[i].y<minY)minY=points[i].y;
            if(points[i].y>maxY)maxY=points[i].y;
            if(points[i].z<minZ)minZ=points[i].z;
            if(points[i].z>maxZ)maxZ=points[i].z;
        }
        if(maxX-minX<8 || maxY-minY<8 || maxZ-minZ<8)return false;
        const float centerX=(float(minX)+maxX)*0.5f,centerZ=(float(minZ)+maxZ)*0.5f;
        for(uint16_t i=0;i<Count;++i) {
            const float angle=atan2f(float(points[i].z)-centerZ,float(points[i].x)-centerX);
            angles_[i]=uint16_t(uint32_t((angle+3.141592653589793f)*10430.37835f));
            heights_[i]=uint32_t(points[i].y-minY)*255U/(maxY-minY);
        }
        started_=now;
        initialized_=true;
        return true;
    }

    template<typename Point, typename Palette>
    bool draw(const Point* points, uint16_t count, uint32_t now, const Options& options, Rgb* output, Palette palette) {
        if(!initialized_ || !points || count!=Count || !output)return false;
        gt_moving::MotionSpec spec;
        spec.period=100;
        spec.speed[0]=options.travelSpeed;
        spec.speed[1]=options.synchronous?options.travelSpeed:options.travelSpeedSecond;
        spec.count[0]=options.count;
        spec.count[1]=options.mode==2 && options.secondEnabled?options.countSecond:0;
        spec.spacing[0]=options.spacing;
        spec.spacing[1]=options.spacingSecond;
        spec.secondOffset=options.symmetric?0:options.phaseOffset;
        spec.reverse=options.reverseDirection;
        spec.interaction=options.interaction;
        spec.randomMask=options.randomMask;
        spec.explosion=options.explosion;
        if(!configured_ || memcmp(&options_,&options,sizeof(options))) {
            options_=options;
            started_=now;
            motion_.reset(spec,now);
            burst_.reset();
            configured_=true;
        }
        motion_.update(spec,now,[&](uint8_t action,float height,uint8_t,uint8_t,uint32_t tick) {
            uint32_t closest=UINT32_MAX;
            uint16_t index=0;
            for(uint16_t i=0;i<Count;++i) {
                const uint8_t h=options.topIsLowY?heights_[i]:uint8_t(255-heights_[i]);
                const uint16_t spin=uint16_t(uint64_t(motion_.motionMs)*options.rotationRate*65536UL/360000UL);
                const uint16_t phase=uint16_t(uint32_t(h)*options.turns*65536UL/255U + (options.reverseRotation ? uint16_t(0U-spin) : spin));
                const int16_t dy=int16_t(h)-int16_t(height*2.55f);
                const uint32_t score=uint32_t(dy*dy)*16U+angularDistance(angles_[i],phase)/16U;
                if(score<closest){closest=score;index=i;}
            }
            burstOptions_=options.explosion;
            if(action==1){burstOptions_.durationMs=120;burstOptions_.sparks=0;}
            burst_.start(index,points,true,tick,burstOptions_);
        });
        frame_=options.mode==3?timeline(now-started_,options):Frame{};
        if(options.mode==3 && frame_.stage==Stage::Clear) {
            for(uint16_t i=0;i<Count;++i)output[i]=Rgb();
            return true;
        }
        const uint32_t rotateMs=options.mode==3?frame_.rotationMs:(options.mode==1?now-started_:motion_.motionMs);
        const uint16_t angle=uint16_t(uint64_t(rotateMs)*options.rotationRate*65536UL/360000UL);
        const uint16_t rotation=options.reverseRotation?uint16_t(0U-angle):angle;
        const uint16_t offset=options.symmetric?32768U:uint32_t(options.phaseOffset)*65536UL/100U;
        const Rgb background=gt_moving::scale(options.background,options.backgroundBrightness);
        const Rgb first=pairColor(options,frame_.cycle,false),second=pairColor(options,frame_.cycle,true);
        const bool repaint=frame_.stage==Stage::Repaint || (options.finish==4 && frame_.cycle>0);
        const Rgb oldFirst=repaint?pairColor(options,frame_.cycle-1,false):background;
        const Rgb oldSecond=repaint?pairColor(options,frame_.cycle-1,true):background;
        for(uint16_t i=0;i<Count;++i) {
            const uint8_t h=options.topIsLowY?heights_[i]:uint8_t(255-heights_[i]);
            const float height=h*100.0f/255.0f;
            const uint16_t phase=uint16_t(angles_[i]-uint32_t(h)*options.turns*65536UL/255U-rotation);
            uint16_t distanceA=32767,distanceB=32767;
            const uint8_t roads=options.mode==1 || options.mode==3?options.count:1;
            const uint8_t roadsB=options.mode==1 || options.mode==3?options.countSecond:1;
            for(uint8_t k=0;k<roads;++k) {
                const uint16_t road=options.spacing?uint32_t(k)*options.spacing*65536UL/100U:uint32_t(k)*65536UL/roads;
                const uint16_t gap=angularDistance(phase,road);
                if(gap<distanceA)distanceA=gap;
            }
            for(uint8_t k=0;k<roadsB;++k) {
                const uint16_t road=(options.mode==2?0:offset)+
                    (options.spacingSecond?uint32_t(k)*options.spacingSecond*65536UL/100U:uint32_t(k)*65536UL/roadsB);
                const uint16_t gap=angularDistance(phase,road);
                if(gap<distanceB)distanceB=gap;
            }
            uint8_t lightA=ribbonLight(distanceA,options.width,options.smooth);
            uint8_t lightB=options.mode && options.secondEnabled?ribbonLight(distanceB,options.widthSecond,options.smoothSecond):0;
            Rgb a=first,b=second;
            if(options.mode==3) {
                const float progressA=options.stepMotion?floorf(frame_.first):frame_.first;
                const float progressB=options.stepMotion?floorf(frame_.second):frame_.second;
                const bool upward=options.finish==4 && frame_.cycle>0 ? true : options.reverseDirection;
                const bool newA=upward?height>=100-progressA:height<=progressA;
                const bool newB=upward?height<=progressB:height>=100-progressB;
                a=newA?first:oldFirst;
                b=newB?second:oldSecond;
            } else if(options.mode!=1) {
                lightA=uint16_t(lightA)*streamCoverage(height,0,options,spec)/100U;
                lightB=uint16_t(lightB)*streamCoverage(height,1,options,spec)/100U;
            }
            if(options.rainbow && options.mode!=3) {
                a=palette(uint8_t(h+(now-started_)/50U));
                b=palette(uint8_t(h+(now-started_)/50U+128U));
            }
            output[i]=background;
            if(lightA && lightB && options.crossing==3)
                gt_moving::brighten(output[i],gt_three::mix(gt_moving::scale(a,lightA),gt_moving::scale(b,lightB),128));
            else if(lightA && (!lightB || options.crossing==1 ||
                    (options.crossing!=2 && distanceA<=distanceB)))gt_moving::brighten(output[i],gt_moving::scale(a,lightA));
            else if(lightB)gt_moving::brighten(output[i],gt_moving::scale(b,lightB));
        }
        burst_.draw(points,true,now,burstOptions_,output);
        return true;
    }

private:
    Rgb pairColor(const Options& options,uint32_t cycle,bool second) const {
        if(options.mode!=3 || options.finish!=4)return second?options.second:options.first;
        if(!options.autoColors)return options.colors[(cycle*2U+(second?1U:0U))%options.colorCount];
        if(!cycle)return second?options.second:options.first;
        return gt_moving::cycleColor(autoStart(options)+(cycle-1U)*2U+(second?1U:0U));
    }

    uint8_t streamCoverage(float height,uint8_t side,const Options& options,const gt_moving::MotionSpec& spec) const {
        float amount=0;
        const float length=side?options.lengthSecond:options.length;
        const bool smooth=side?options.smoothSecond:options.smooth;
        for(uint8_t stream=0;stream<spec.count[side];++stream) {
            float head=motion_.position[side][stream];
            if(options.stepMotion)head=floorf(head);
            float behind=motion_.direction[side][stream]*(head-height);
            if(behind<0)behind+=100;
            float light=0;
            if(behind<length) {
                light=smooth?fminf(1.0f,length-behind):1;
                if(side?options.fadingTailSecond:options.fadingTail)light*=1-behind/length;
            }
            else if(options.trail)light=options.trailBrightness/100.0f;
            if(light>amount)amount=light;
        }
        return uint8_t(amount*100);
    }
};
} // namespace gt_spiral
