// Spatial invariance: cable permutation cannot change the geometry shader.
#include <cassert>
#include <cstdio>
#include "spatial_spiral.h"
struct Point { uint8_t x,y,z; };
int main() {
    const int count=395;
    Point points[count], permuted[count];
    gt_three::Rgb a[count], b[count];
    for(int i=0;i<count;++i) {
        const float angle=i*2.399963f;
        points[i]={uint8_t(128+100*cosf(angle)),uint8_t(i*255/(count-1)),uint8_t(128+100*sinf(angle))};
    }
    for(int i=0;i<count;++i)permuted[i]=points[(i*73)%count];
    auto palette=[](uint8_t value){return gt_moving::cycleColor(value/36);};
    for(uint8_t mode=0;mode<4;++mode) {
        gt_spiral::Renderer<count> first,second;
        assert(first.reset(points,count,0) && second.reset(permuted,count,0));
        gt_spiral::Options options; options.mode=mode;options.interaction=0;
        for(uint32_t tick=0;tick<20000;tick+=33) {
            assert(first.draw(points,count,tick,options,a,palette));
            assert(second.draw(permuted,count,tick,options,b,palette));
            for(int i=0;i<count;++i) {
                const auto expected=a[(i*73)%count];
                assert(expected.r==b[i].r && expected.g==b[i].g && expected.b==b[i].b);
            }
        }
    }
    puts("PASS: all four Spiral modes are invariant under cable permutation");
}
