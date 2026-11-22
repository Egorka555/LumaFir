#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <vector>

#define GT_SNOW_LANDING_TRACE
#include "gyvertwink_three_effects.h"

using namespace gt_three;
constexpr uint16_t count=395;
constexpr uint8_t sectors=12;
struct Point { uint8_t x,y,z; };
static Point points[count];
static Rgb frame[count];
static std::vector<SnowLandingEvent> events;
static bool printTrace=false;

static void trace(const SnowLandingEvent& e) {
    events.push_back(e);
    if (!printTrace) return;
    static const char* const names[]={"placed","saturated","outside","clearing","no_accumulation"};
    printf("%u,%u,%u,%u,%u,%u,%d,%s\n",e.id,e.timeMs,e.lane,e.x,e.y,e.z,e.led,
           names[uint8_t(e.result)]);
}

static uint8_t laneOf(Point p) {
    uint8_t minX=255,maxX=0,minZ=255,maxZ=0;
    for (auto led : points) {
        minX=std::min(minX,led.x); maxX=std::max(maxX,led.x);
        minZ=std::min(minZ,led.z); maxZ=std::max(maxZ,led.z);
    }
    auto angle=atan2f(float(int(p.z)-(minZ+maxZ)/2),float(int(p.x)-(minX+maxX)/2));
    if (angle<0) angle+=6.2831853f;
    return uint8_t(angle*sectors/6.2831853f)%sectors;
}

struct Summary {
    uint32_t firstHit=0;
    uint16_t placed=0, saturated=0;
    bool independent=false, repeated=false, clear=false, continued=false, resumed=false;
};

template<uint8_t Particles>
static Summary run(SnowRun mode,uint8_t speed,uint16_t interval,bool jitter,
                   SnowEnd ending=SnowEnd::GlobalFade) {
    Snow<count,Particles,sectors> engine;
    engine.traceLandings(trace);
    SnowOptions settings;
    settings.run=mode;
    settings.fallSpeed=speed;
    settings.fillSpeed=100;
    settings.clearSpeed=100;
    settings.intensity=100;
    settings.flake=SnowFlake::MeteorThree;
    settings.falling=Rgb(0,0,255);
    settings.accumulated=Rgb(255,0,0);
    settings.clear=ending;
    settings.sway=true;
    uint8_t top=0,bottom=0;
    assert(scanY(points,count,top,bottom));
    std::vector<uint16_t> lanes[sectors];
    uint16_t expectedTotal=0;
    for (uint16_t i=0;i<count;++i) {
        if (mode==SnowRun::NoAccumulation) continue;
        if (mode==SnowRun::FillBottomThird && normalizedY(points[i].y,top,bottom,true)<170) continue;
        lanes[laneOf(points[i])].push_back(i);
        ++expectedTotal;
    }
    for (auto& lane : lanes) {
        std::stable_sort(lane.begin(),lane.end(),[](uint16_t a,uint16_t b) {return points[a].y>points[b].y;});
    }
    size_t consumed[sectors]={};
    bool lit[count]={};
    Summary summary;
    std::set<uint32_t> completed;
    std::set<uint8_t> touched;
    uint32_t now=0, step=0;
    const uint32_t limit=mode==SnowRun::NoAccumulation ? 20000 : (speed<10 ? 30000 : 720000);
    while (now<=limit) {
        events.clear();
        assert(engine.draw(points,count,now,settings,frame));
        bool moving=false;
        for (uint16_t i=0;i<count;++i) moving |= frame[i].b>0;
        if (summary.clear && !engine.clearing()) {
            bool fresh[count]={};
            for (const auto& e : events) {
                if (e.result==SnowLandingResult::Placed) fresh[e.led]=true;
            }
            for (uint16_t i=0;i<count;++i) assert(engine.deposited(i)==(fresh[i] ? 255 : 0));
            if (moving || !events.empty()) {
                summary.resumed=true;
                break;
            }
            now+=interval;
            continue;
        }
        size_t additions=0;
        for (auto e : events) {
            assert(e.timeMs==now && completed.insert(e.id).second);
            if (e.result==SnowLandingResult::Placed) {
                assert(!summary.clear && !engine.clearing());
                assert(consumed[e.lane]<lanes[e.lane].size());
                const auto led=lanes[e.lane][consumed[e.lane]++];
                assert(e.led==led && e.x==points[led].x && e.y==points[led].y && e.z==points[led].z);
                assert(!lit[led] && frame[led].r==255 && frame[led].b==0);
                lit[led]=true;
                ++additions;
                if (!summary.placed) summary.firstHit=now;
                ++summary.placed;
                summary.repeated |= consumed[e.lane]>1;
                touched.insert(e.lane);
            } else {
                assert(e.led==-1);
                if (e.result==SnowLandingResult::Saturated) {
                    assert(!lanes[e.lane].empty() && consumed[e.lane]==lanes[e.lane].size());
                    ++summary.saturated;
                }
                if (e.result==SnowLandingResult::OutsideLayer) assert(lanes[e.lane].empty());
                if (e.result==SnowLandingResult::Clearing) assert(mode==SnowRun::FillBottomThird);
                if (e.result==SnowLandingResult::NoAccumulation) assert(mode==SnowRun::NoAccumulation);
            }
        }
        assert(additions<=Particles);
        summary.independent=touched.size()>1;
        if (!summary.clear && !engine.clearing()) {
            for (uint16_t i=0;i<count;++i) {
                assert(engine.deposited(i)==(lit[i] ? 255 : 0));
                assert(frame[i].r==(lit[i] ? 255 : 0));
            }
        }
        if (engine.clearing()) {
            summary.clear=true;
            assert(summary.placed==expectedTotal);
            if (mode==SnowRun::FillTree) assert(!moving && events.empty());
            else summary.continued |= moving;
        }
        now+=jitter && (++step%7==0) ? 211 : interval;
    }
    return summary;
}

int main(int argc,char** argv) {
    static_assert(sizeof(Point)==3,"Packed physical map");
    assert(argc==2 || (argc==3 && !strcmp(argv[2],"--trace")));
    printTrace=argc==3;
    const auto input=fopen(argv[1],"rb");
    assert(input && fread(points,sizeof(Point),count,input)==count && fgetc(input)==EOF);
    fclose(input);
    if (printTrace) puts("flake_id,time_ms,sector,x,y,z,led,result");

    const auto single=run<1>(SnowRun::FillTree,100,17,false);
    const auto irregular=run<1>(SnowRun::FillTree,100,93,true);
    const auto slow=run<1>(SnowRun::FillTree,1,33,false);
    const auto dense=run<24>(SnowRun::FillTree,100,33,false);
    const auto instant=run<24>(SnowRun::FillTree,100,112,true,SnowEnd::Instant);
    const auto third=run<24>(SnowRun::FillBottomThird,75,97,true);
    const auto fallingOnly=run<24>(SnowRun::NoAccumulation,50,41,true);

    assert(single.placed==count && single.independent && single.repeated && single.saturated && single.clear && single.resumed);
    assert(irregular.placed==count && irregular.clear);
    assert(abs(int(single.firstHit)-int(irregular.firstHit))<=211);
    assert(slow.placed && slow.firstHit>single.firstHit*8);
    assert(dense.placed==count && dense.clear && dense.saturated);
    assert(instant.placed==count && instant.clear);
    assert(third.placed>0 && third.placed<count && third.clear && third.continued && third.resumed);
    assert(!fallingOnly.placed && !fallingOnly.clear);
    printf("PASS: 395 mapped LEDs, one new LED per landing, same-sector growth, saturation, both clear modes, speed and variable intervals\n");
}
