#pragma once
// LumaFir: three independent 3D effect algorithms.
// Portable C++11, no heap allocation, Arduino/FastLED/HA independent.
// Original implementation for the user's specification, November 2026.
// Integration requires explicit settings/API/UI schema and journal migration.

#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <string.h>

namespace gt_three {

struct Rgb {
    uint8_t r, g, b;
    Rgb(uint8_t red=0, uint8_t green=0, uint8_t blue=0) : r(red), g(green), b(blue) {}
};

inline uint8_t clamp8(int32_t a) { return a < 0 ? 0 : (a > 255 ? 255 : uint8_t(a)); }
inline uint32_t sweepDuration(uint8_t speed, uint32_t slow, uint32_t fast) {
    const uint32_t setting = speed > 100 ? 100 : speed;
    // A quadratic rate gives fine control near zero while retaining the full range.
    return slow * 10000UL / (10000UL + (slow / fast - 1U) * setting * setting);
}
inline uint8_t clampPercent(uint8_t a) { return a > 100 ? 100 : a; }
inline uint32_t hash32(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dUL; x ^= x >> 15; x *= 0x846ca68bUL; return x ^ (x >> 16);
}
inline uint8_t mix8(uint8_t a, uint8_t b, uint8_t k) {
    return uint8_t((uint16_t(a) * (255U-k) + uint16_t(b)*k + 127U) / 255U);
}
inline Rgb mix(Rgb a, Rgb b, uint8_t k) {
    return Rgb(mix8(a.r,b.r,k), mix8(a.g,b.g,k), mix8(a.b,b.b,k));
}
inline Rgb dim(Rgb a, uint8_t k) {
    return Rgb(uint16_t(a.r)*k/255U, uint16_t(a.g)*k/255U, uint16_t(a.b)*k/255U);
}
inline Rgb maxColors(Rgb a, Rgb b) {
    return Rgb(a.r>b.r?a.r:b.r, a.g>b.g?a.g:b.g, a.b>b.b?a.b:b.b);
}
inline uint8_t easedTriangle(uint8_t phase) {
    // Smoothly pulsing 0..255..0 without a discontinuity at the ends.
    const uint8_t x = phase < 128 ? uint8_t(phase*2) : uint8_t((255-phase)*2);
    return uint8_t((uint16_t(x)*x*(765U-2U*x) + 32512UL) / 65025UL);
}
inline int16_t signedWave(uint16_t phase) { return int16_t(easedTriangle(uint8_t(phase))) * 2 - 255; }
inline uint16_t normalizedY(uint8_t y, uint8_t minY, uint8_t maxY, bool topIsLowY) {
    if (maxY <= minY) return 0;
    uint16_t n = uint16_t((uint32_t(y-minY)*255U)/(maxY-minY));
    return topIsLowY ? n : uint16_t(255U-n);
}

template<typename P>
inline bool scanY(const P* points, uint16_t count, uint8_t& minY, uint8_t& maxY) {
    if (!points || !count) return false;
    minY=255; maxY=0;
    for (uint16_t i=0;i<count;++i) {
        if (points[i].y<minY) minY=points[i].y;
        if (points[i].y>maxY) maxY=points[i].y;
    }
    return minY<maxY;
}

// ------------------------------- RING -------------------------------
struct RingOptions {
    Rgb background = Rgb(255,0,0);
    Rgb ring = Rgb(255,255,255);
    uint8_t count = 1;               // 1..3, evenly spaced
    uint8_t scale = 30;              // 1..100, ring thickness
    uint8_t speed = 50;              // 0..100; 0 freezes movement
    bool reverse = false;            // false: top to bottom
    bool softEdge = false;           // hard or smooth transition
    bool breathe = false;            // per-LED brightness independent of color
    uint8_t minBrightness = 30;      // 1..100% of global brightness
    uint8_t maxBrightness = 100;     // 1..100% of global brightness
    uint8_t breatheSpeed = 50;       // 1..100
    bool topIsLowY = true;          // must be checked against 3D map orientation
};

class Ring {
    uint32_t phase_ = 0;
    uint32_t lastMs_ = 0;
    bool initialized_ = false;
public:
    uint32_t phase() const { return phase_; }
    void reset(uint32_t nowMs) { phase_=0;lastMs_=nowMs;initialized_=true; }
    template<typename P>
    bool draw(const P* points, uint16_t n, uint32_t nowMs,
                     const RingOptions& settings, Rgb* out) {
        if (!out || !points || !n) return false;
        uint8_t top, bottom;
        if (!scanY(points,n,top,bottom)) return false;
        const uint8_t rings = settings.count < 1 ? 1 : (settings.count > 3 ? 3 : settings.count);
        constexpr uint32_t period = 65536;
        const uint32_t width = 256U + uint32_t(clampPercent(settings.scale))*(period - 2304U)/100U;
        const uint32_t half = width / 2U;
        const uint32_t feather = width/3U > 256U ? width/3U : 256U;
        if (!initialized_) reset(nowMs);
        const uint32_t dt = nowMs-lastMs_;
        lastMs_ = nowMs;
        if (settings.speed) {
            const uint32_t travelMs = sweepDuration(settings.speed, 30000, 600);
            const uint32_t increment = uint32_t((uint64_t(dt) << 32) / travelMs);
            phase_ = settings.reverse ? phase_-increment : phase_+increment;
        }
        const uint16_t center = uint16_t(phase_ >> 16);
        const uint8_t lo = settings.minBrightness < 1 ? 1 : clampPercent(settings.minBrightness);
        const uint8_t hi = settings.maxBrightness < lo ? lo : clampPercent(settings.maxBrightness);
        for (uint16_t i=0;i<n;++i) {
            const uint32_t height = uint32_t(points[i].y-top)*period/(bottom-top);
            const uint32_t y = settings.topIsLowY ? height : period-height;
            const uint16_t offset = uint16_t(y*rings-center);
            const uint32_t distance = offset > period/2 ? period-offset : offset;
            uint8_t opacity = 0;
            if (distance <= half) {
                opacity = !settings.softEdge || half-distance >= feather ? 255 :
                    uint8_t((half-distance)*255U/feather);
            }
            Rgb color = mix(settings.background, settings.ring, opacity);
            if (settings.breathe) {
                const uint32_t h=hash32(uint32_t(i)+0x9b5d0fe1UL);
                const uint32_t base = 9000UL - uint32_t(clampPercent(settings.breatheSpeed))*75UL;
                const uint32_t period = base * (75U + (h & 63U)) / 100U;
                const uint8_t wave=easedTriangle(uint8_t((uint64_t(nowMs)*256ULL / (period ? period : 1)) + (h >> 16)));
                const uint8_t percent=uint8_t(lo+(uint16_t(hi-lo)*wave+127U)/255U);
                color=dim(color, uint8_t(uint16_t(percent)*255U/100U));
            }
            out[i]=color;
        }
        return true;
    }
};

// ------------------------------ PAINT -------------------------------
enum class PaintColors : uint8_t { Sequential, RandomPalette, RandomRGB };
enum class PaintBorder : uint8_t { Flat, Wavy, Irregular };
enum class PaintDirection : uint8_t { TopToBottom, BottomToTop, Alternate };
struct PaintOptions {
    Rgb colors[8] = {Rgb(255,0,0),Rgb(255,255,255)};
    uint8_t colorCount = 2;
    PaintColors colorMode=PaintColors::Sequential;
    PaintBorder border=PaintBorder::Flat;
    PaintDirection direction=PaintDirection::TopToBottom;
    uint8_t irregularity=30;         // 0..100, alive/waving while in motion
    bool softEdge=false;
    uint8_t blendWidth=15;           // 1..100, feather of the boundary
    uint8_t speed=50;                // 0..100, 0 freezes active paint
    uint16_t holdSeconds=5;          // 0..3600
    bool topIsLowY=true;
    // Uses the former trailing padding. Zero in older records means the default.
    uint8_t contrastEncoded=0;
    uint8_t contrast() const { return contrastEncoded && contrastEncoded<=101 ? contrastEncoded-1 : 60; }
};
static_assert(sizeof(PaintOptions)==36 && offsetof(PaintOptions, contrastEncoded)==35,
              "Existing Flash settings must retain their layout");

inline uint32_t colorDistance(Rgb a, Rgb b) {
    // Redmean distance approximates visual sensitivity to sRGB channel changes.
    const int32_t mean = (uint16_t(a.r)+b.r)/2;
    const int32_t r = int32_t(a.r)-b.r, g = int32_t(a.g)-b.g, blue = int32_t(a.b)-b.b;
    return ((512+mean)*r*r >> 8) + 4*g*g + ((767-mean)*blue*blue >> 8);
}

template<uint16_t Capacity=500>
class Paint {
    uint8_t painted_[Capacity] = {};
    uint16_t n_=0;
    uint32_t lastMs_=0;
    uint32_t progressQ16_=0;
    uint32_t holdFrom_=0;
    uint32_t rng_=0x72bc4531UL;
    uint32_t cycle_=0;
    uint32_t waveMs_=0;
    bool initialized_=false;
    bool holding_=false;
    Rgb before_,after_;

    uint32_t random32() { rng_=hash32(rng_+0x9e3779b9UL); return rng_; }
    uint8_t nextColorIndex(uint8_t last, uint8_t n) {
        if (n<=1) return 0;
        const uint8_t pick = uint8_t(random32() % (n-1));
        return uint8_t(pick>=last ? pick+1U : pick);
    }
    Rgb contrasting(Rgb previous, uint8_t contrast) {
        const uint32_t threshold = 20000UL + uint32_t(contrast)*1200UL;
        for (uint8_t attempt=0; attempt<8; ++attempt) {
            const uint32_t r=random32();
            const Rgb candidate(r, r >> 8, r >> 16);
            if (colorDistance(previous,candidate)>=threshold) return candidate;
        }
        const Rgb black, white(255,255,255);
        return colorDistance(previous,black)>colorDistance(previous,white) ? black : white;
    }

    void chooseTarget(const PaintOptions& o) {
        const uint8_t n=o.colorCount>8?8:(o.colorCount?o.colorCount:1);
        if (o.colorMode==PaintColors::RandomRGB) {
            after_=contrasting(before_, o.contrast());
        } else if (o.colorMode==PaintColors::RandomPalette) {
            uint8_t old=0;
            for (uint8_t i=0; i<n; ++i) {
                if (!colorDistance(before_,o.colors[i])) { old=i; break; }
            }
            after_=o.colors[nextColorIndex(old,n)];
        } else {
            after_=o.colors[(cycle_+1U)%n];
        }
    }

    static int32_t offset(uint8_t x, uint8_t z, uint16_t index, uint32_t nowMs, const PaintOptions& o) {
        const uint32_t phase = nowMs % 11520U;
        const int32_t a = int32_t((x*2U+z)*45U+phase);
        const auto wave = [](uint32_t t) {
            const uint8_t part = uint8_t((t%45U)*255U/45U);
            const auto base = uint8_t(t/45U);
            return int32_t(signedWave(base))*(255-int32_t(part)) + int32_t(signedWave(base+1))*part;
        };
        int32_t height = wave(a);
        if (o.border==PaintBorder::Irregular) {
            const uint32_t seed = hash32(index+0xc9de23UL);
            height = (height*2 + wave(x*117U+z*209U+phase*2U) +
                      wave((seed&255U)*45U+phase))/4;
        }
        return height*int32_t(clampPercent(o.irregularity))*128/65025;
    }
public:
    bool holding() const { return holding_; }
    uint32_t cycle() const { return cycle_; }
    void reset(uint32_t nowMs,const PaintOptions& o,uint16_t count) {
        n_=count<=Capacity ? count : 0;
        memset(painted_, 0, n_);
        lastMs_=nowMs; progressQ16_=0; holdFrom_=nowMs; cycle_=0; initialized_=n_!=0;
        waveMs_=0; holding_=false;
        before_=o.colors[0];
        rng_=hash32(nowMs ^ 0xad13c549UL);
        chooseTarget(o);
    }
    template<typename P>
    bool draw(const P* points,uint16_t count,uint32_t nowMs,const PaintOptions& o,Rgb* out) {
        if(!points||!out||!count||count>Capacity) return false;
        uint8_t top,bottom;
        if(!scanY(points,count,top,bottom)) return false;
        if(!initialized_ || n_!=count) reset(nowMs,o,count);
        const uint32_t dt=nowMs-lastMs_;
        lastMs_=nowMs;
        uint32_t motionMs=dt;
        if (holding_ && nowMs-holdFrom_>=uint32_t(o.holdSeconds)*1000UL) {
            const uint32_t beyondHold=nowMs-holdFrom_-uint32_t(o.holdSeconds)*1000UL;
            motionMs=beyondHold<dt ? beyondHold : dt;
            before_=after_;
            ++cycle_;
            chooseTarget(o);
            memset(painted_,0,count);
            holding_=false;
            progressQ16_=0;
        }
        if (!holding_ && o.speed) {
            const uint32_t duration=sweepDuration(o.speed,25000,500);
            const uint64_t next=progressQ16_+uint64_t(motionMs)*65536UL/duration;
            progressQ16_=next>65536U?65536U:next;
            waveMs_+=motionMs;
        }
        constexpr int32_t extent=255*256;
        const int32_t amplitude=o.border==PaintBorder::Flat?0:int32_t(clampPercent(o.irregularity))*128;
        const int32_t feather=o.softEdge ? (1+clampPercent(o.blendWidth)*80U/100U)*256 :
            (amplitude ? 384 : 0);
        const int32_t margin=amplitude+feather+256;
        const int32_t front=-margin+int32_t(uint64_t(progressQ16_)*(extent+2*margin)/65536U);
        if(!holding_) {
            const bool finished=progressQ16_>=65536U;
            for(uint16_t i=0;i<count;++i) {
                if(finished) {painted_[i]=255;continue;}
                const int32_t height=int32_t(points[i].y-top)*extent/(bottom-top);
                const int32_t y=o.topIsLowY ? height : extent-height;
                const int32_t travel=o.direction==PaintDirection::BottomToTop ||
                    (o.direction==PaintDirection::Alternate && (cycle_&1U)) ? extent-y : y;
                const int32_t local=amplitude ? offset(points[i].x,points[i].z,i,waveMs_,o) : 0;
                const int32_t delta=front+local-travel;
                const uint8_t opacity=feather ? clamp8((delta+feather/2)*255/feather) : (delta>=0?255:0);
                // Never restore an already painted LED to its former color.
                if(opacity>painted_[i]) painted_[i]=opacity;
            }
            if(finished) { holding_=true;holdFrom_=nowMs; }
        }
        for(uint16_t i=0;i<count;++i) out[i]=mix(before_,after_,painted_[i]);
        return true;
    }
};

// ------------------------------ SNOW --------------------------------
enum class SnowRun : uint8_t { FillTree, NoAccumulation, FillBottomThird };
enum class SnowEnd : uint8_t { Instant, GlobalFade, MeltTopDown, DominoAvalanche, Random };
enum class SnowFlake : uint8_t { SinglePixel, MeteorThree };
struct SnowOptions {
    SnowRun run=SnowRun::FillTree;
    SnowEnd clear=SnowEnd::DominoAvalanche;
    SnowFlake flake=SnowFlake::SinglePixel;
    Rgb falling=Rgb(255,255,255);
    Rgb accumulated=Rgb(160,200,255);
    uint8_t intensity=50;        // 1..100, concurrent falling flakes
    uint8_t fallSpeed=50;        // 1..100, movement rate
    uint8_t fillSpeed=50;        // 1..100, accumulation rate
    uint8_t clearSpeed=50;       // 1..100, clearing speed
    bool sway=false;            // fall vertically or with gentle sideways oscillation
    bool topIsLowY=true;
};

#ifdef GT_SNOW_LANDING_TRACE
enum class SnowLandingResult : uint8_t { Placed, Saturated, OutsideLayer, Clearing, NoAccumulation };
struct SnowLandingEvent {
    uint32_t id, timeMs;
    uint8_t lane, x, y, z;
    int16_t led;
    SnowLandingResult result;
};
using SnowLandingTrace = void (*)(const SnowLandingEvent&);
#endif

template<uint16_t Capacity=500,uint8_t ParticleCapacity=24,uint8_t LaneCount=12>
class Snow {
    static_assert(ParticleCapacity>0 && LaneCount>2,"Invalid snow engine dimensions");
    static constexpr uint16_t none=0xffff;
    struct Particle {
        uint32_t clock, vertical;
        uint8_t lane, phase;
        bool falling;
#ifdef GT_SNOW_LANDING_TRACE
        uint32_t id;
#endif
    };
    Particle particles_[ParticleCapacity];
    uint8_t ledLane_[Capacity];
    uint8_t ledY_[Capacity];
    uint8_t snow_[Capacity];
    uint16_t next_[Capacity];
    uint16_t first_[LaneCount];
    uint16_t nextFree_[LaneCount];
    uint16_t surface_[LaneCount];
    uint8_t lanes_[LaneCount];
    uint8_t laneCount_=0;
    uint16_t n_=0, filled_=0, eligible_=0;
    uint32_t lastMs_=0, rng_=0, clearElapsed_=0;
    uint8_t avalancheStart_=0, lastRun_=255;
    bool clearing_=false, ready_=false, topLow_=true;
    SnowEnd currentEnd_=SnowEnd::Instant;
#ifdef GT_SNOW_LANDING_TRACE
    SnowLandingTrace landingTrace_=nullptr;
    uint32_t landingSerial_=0;
#endif

    uint32_t random32() { rng_=hash32(rng_+0x9e3779b9UL); return rng_; }
    static bool eligible(uint8_t y, SnowRun mode) {
        return mode==SnowRun::FillTree || (mode==SnowRun::FillBottomThird && y>=170);
    }
    void emptyLayer(SnowRun run) {
        memset(snow_,0,n_);
        for (uint8_t lane=0; lane<LaneCount; ++lane) {
            const auto first=first_[lane];
            nextFree_[lane]=first!=none && eligible(ledY_[first],run) ? first : none;
            surface_[lane]=none;
        }
        filled_=0;
        clearing_=false;
        clearElapsed_=0;
    }
    void beginClearing(const SnowOptions& o) {
        clearing_=true;
        clearElapsed_=0;
        avalancheStart_=uint8_t(random32()%LaneCount);
        currentEnd_=o.clear==SnowEnd::Random ? static_cast<SnowEnd>(random32()%4U) : o.clear;
        if (o.run==SnowRun::FillTree) {
            for (auto& particle : particles_) particle.falling=false;
        }
    }
    void stagger(uint32_t now) {
        for (uint8_t i=0; i<ParticleCapacity; ++i) {
            particles_[i].falling=false;
            particles_[i].clock=now+(i ? 40U+random32()%1500U : 0U);
        }
    }
    void spawn(Particle& p,uint32_t now) {
        p.clock=now;
        p.falling=true;
        p.phase=uint8_t(random32());
        p.vertical=0;
        p.lane=lanes_[random32()%laneCount_];
#ifdef GT_SNOW_LANDING_TRACE
        p.id=++landingSerial_;
#endif
    }
    uint16_t findPixel(uint8_t lane,int16_t y,uint16_t head=none,uint16_t other=none) const {
        uint16_t best=none;
        int16_t closest=13;
        for (uint16_t i=first_[lane]; i!=none; i=next_[i]) {
            if (i==head || i==other) continue;
            const int16_t d=int16_t(ledY_[i])-y;
            const int16_t distance=d<0 ? -d : d;
            // Tail pixels must be higher than the head and the previous tail.
            if (distance>=closest || (head!=none && ledY_[i]>=ledY_[head]) ||
                (other!=none && ledY_[i]>=ledY_[other])) continue;
            closest=distance;
            best=i;
        }
        return best;
    }
    uint8_t snowAlpha(uint16_t i,uint8_t progress) const {
        const uint8_t mass=snow_[i];
        if (!mass || !clearing_) return mass;
        if (currentEnd_==SnowEnd::GlobalFade) return mix8(mass,0,progress);
        if (currentEnd_==SnowEnd::MeltTopDown) {
            const int32_t fade=(int32_t(ledY_[i])*232/255-progress)*12+255;
            return mix8(0,mass,clamp8(fade));
        }
        if (currentEnd_==SnowEnd::DominoAvalanche) {
            const uint8_t lane=uint8_t((ledLane_[i]+LaneCount-avalancheStart_)%LaneCount);
            const uint16_t release=uint16_t(lane)*120U/LaneCount+uint16_t(ledY_[i])*110U/255U;
            return mix8(0,mass,clamp8((int32_t(release)-progress)*10+255));
        }
        return 0;
    }
    void land(uint8_t lane,uint16_t target,SnowRun run) {
        snow_[target]=255;
        surface_[lane]=target;
        const auto next=next_[target];
        nextFree_[lane]=next!=none && eligible(ledY_[next],run) ? next : none;
        ++filled_;
    }
public:
#ifdef GT_SNOW_LANDING_TRACE
    void traceLandings(SnowLandingTrace trace) { landingTrace_=trace; }
#endif
    uint8_t activeEnding() const { return uint8_t(currentEnd_); }
    uint8_t fillLevel() const {
        if (!eligible_) return 0;
        return uint32_t(filled_)*(lastRun_==uint8_t(SnowRun::FillBottomThird) ? 85U : 255U)/eligible_;
    }
    bool clearing() const { return clearing_; }
    uint8_t deposited(uint16_t pixel) const { return pixel<n_ ? snow_[pixel] : 0; }
    template<typename P>
    bool reset(const P* points,uint16_t count,uint32_t nowMs,bool topIsLowY=true) {
        ready_=false;
        if (!points || !count || count>Capacity) return false;
        uint8_t top,bottom;
        if (!scanY(points,count,top,bottom)) return false;
        n_=count; lastMs_=nowMs; rng_=hash32(nowMs+0x199a543UL);
        uint8_t minX=255,maxX=0,minZ=255,maxZ=0;
        for (uint16_t i=0;i<count;++i) {
            if (points[i].x<minX) minX=points[i].x;
            if (points[i].x>maxX) maxX=points[i].x;
            if (points[i].z<minZ) minZ=points[i].z;
            if (points[i].z>maxZ) maxZ=points[i].z;
        }
        const int32_t centerX=(uint16_t(minX)+maxX)/2, centerZ=(uint16_t(minZ)+maxZ)/2;
        for (auto& head : first_) head=none;
        for (uint16_t i=0;i<count;++i) {
            const float angle=atan2f(float(int32_t(points[i].z)-centerZ),float(int32_t(points[i].x)-centerX));
            const float positive=angle<0 ? angle+6.2831853f : angle;
            const uint8_t lane=uint8_t(positive*LaneCount/6.2831853f)%LaneCount;
            ledLane_[i]=lane;
            ledY_[i]=uint8_t(normalizedY(points[i].y,top,bottom,topIsLowY));
            // Walk upward through physical LEDs in this sector. Equal heights
            // are distinct LEDs and keep their original strip order.
            uint16_t* link=&first_[lane];
            while (*link!=none && ledY_[*link]>=ledY_[i]) link=&next_[*link];
            next_[i]=*link;
            *link=i;
        }
        laneCount_=0;
        for (uint8_t lane=0; lane<LaneCount; ++lane) {
            if (first_[lane]!=none) lanes_[laneCount_++]=lane;
        }
        emptyLayer(SnowRun::NoAccumulation);
        eligible_=0;
        topLow_=topIsLowY;
        lastRun_=255;
        ready_=true;
        return true;
    }
    template<typename P>
    bool draw(const P* points,uint16_t count,uint32_t nowMs,const SnowOptions& o,Rgb* out) {
        if (!out || !count || count>Capacity) return false;
        if ((!ready_ || n_!=count || topLow_!=o.topIsLowY) && !reset(points,count,nowMs,o.topIsLowY)) return false;
        if (lastRun_!=uint8_t(o.run)) {
            emptyLayer(o.run);
            stagger(nowMs);
            eligible_=0;
            for (uint16_t i=0; i<count; ++i) eligible_+=eligible(ledY_[i],o.run);
            lastRun_=uint8_t(o.run);
        }
        const uint32_t dt=nowMs-lastMs_;
        lastMs_=nowMs;
        const uint32_t duration=7000UL-uint32_t(clampPercent(o.clearSpeed))*60UL;
        if (clearing_) {
            if (currentEnd_==SnowEnd::Instant || clearElapsed_>=duration || dt>=duration-clearElapsed_) {
                emptyLayer(o.run);
                if (o.run==SnowRun::FillTree) stagger(nowMs);
            } else clearElapsed_+=dt;
        } else if (eligible_ && filled_==eligible_) {
            // The preceding frame includes the final LED before any clearing starts.
            beginClearing(o);
        }
        const bool falling=!(clearing_ && o.run==SnowRun::FillTree);
        const uint8_t active=1U+uint16_t(clampPercent(o.intensity))*(ParticleCapacity-1U)/100U;
        const uint32_t rate=15U+uint32_t(clampPercent(o.fallSpeed))*3U;
        memset(static_cast<void*>(out),0,count*sizeof(Rgb));
        if (falling) for (uint8_t j=0; j<active; ++j) {
            auto& p=particles_[j];
            uint32_t elapsed=dt;
            if (!p.falling) {
                if (int32_t(nowMs-p.clock)<0) continue;
                elapsed=nowMs-p.clock;
                spawn(p,p.clock);
            }
            // Integrate in thousandths of a height unit, preserving progress
            // across frame rates and processing a crossed surface even in a gap.
            const auto position=elapsed>=18000U ? 255000UL : p.vertical+elapsed*rate;
            const uint16_t fraction=uint16_t(position/1000U);
            const bool deposits=o.run!=SnowRun::NoAccumulation && !clearing_;
            const uint16_t free=deposits ? nextFree_[p.lane] : none;
            const uint16_t target=free!=none ? free : (deposits ? surface_[p.lane] : none);
            const uint8_t landingY=target!=none ? ledY_[target] : 255;
            if (fraction>=landingY) {
                if (free!=none) land(p.lane,free,o.run);
#ifdef GT_SNOW_LANDING_TRACE
                if (landingTrace_) {
                    const auto anchor=target!=none ? target : first_[p.lane];
                    const auto result=free!=none ? SnowLandingResult::Placed :
                        target!=none ? SnowLandingResult::Saturated :
                        clearing_ ? SnowLandingResult::Clearing :
                        o.run==SnowRun::NoAccumulation ? SnowLandingResult::NoAccumulation :
                        SnowLandingResult::OutsideLayer;
                    landingTrace_({p.id,nowMs,p.lane,points[anchor].x,points[anchor].y,points[anchor].z,
                                   free==none ? int16_t(-1) : int16_t(free),result});
                }
#endif
                p.falling=false;
                uint32_t wait=80U+random32()%700U;
                if (deposits) wait=wait*(150U-clampPercent(o.fillSpeed))/100U;
                const auto crossing=uint32_t(landingY)*1000U;
                const auto untilHit=crossing>p.vertical ? (crossing-p.vertical+rate-1U)/rate : 0UL;
                // If the surface rose past this flake in the current frame,
                // the impact happens now, at the newly exposed LED.
                const auto timeSinceHit=untilHit && untilHit<=elapsed ? elapsed-untilHit : 0UL;
                p.clock=nowMs-(timeSinceHit<wait ? timeSinceHit : 0)+wait;
                continue;
            }
            p.vertical=position;
            const uint32_t age=nowMs-p.clock;
            const int16_t y=int16_t(fraction);
            // Near the top sectors converge. In a sparse sector the flake can
            // pass through a gap, without jumping to the opposite side.
            uint8_t lane=p.lane;
            if (o.sway && (target==none || ledY_[target]-y>20)) {
                const int16_t wave=signedWave(uint8_t(age/14U+p.phase));
                if (wave>150) lane=(lane+1U)%LaneCount;
                if (wave< -150) lane=(lane+LaneCount-1U)%LaneCount;
                if (first_[lane]==none) lane=p.lane;
            }
            auto head=findPixel(lane,y);
            if (head==none && y<12) {
                for (uint8_t l=0; l<laneCount_ && head==none; ++l) head=findPixel(lanes_[l],y);
            }
            if (head==none) continue;
            out[head]=o.falling;
            if (o.flake==SnowFlake::MeteorThree && y>=7) {
                const auto tail=findPixel(lane,y-7,head);
                if (tail==none) continue;
                out[tail]=maxColors(out[tail],dim(o.falling,128));
                const auto tip=findPixel(lane,y-14,head,tail);
                if (tip!=none && y>=14) out[tip]=maxColors(out[tip],dim(o.falling,51));
            }
        }
        const uint8_t progress=uint8_t(clearElapsed_*255U/duration);
        bool visibleSnow=false;
        for (uint16_t i=0; i<count; ++i) {
            const auto alpha=snowAlpha(i,progress);
            if (alpha) {
                visibleSnow=true;
                out[i]=dim(o.accumulated,alpha);
            }
        }
        if (clearing_ && !visibleSnow && currentEnd_!=SnowEnd::Instant) {
            emptyLayer(o.run);
            if (o.run==SnowRun::FillTree) stagger(nowMs);
        }
        return true;
    }
};

}
