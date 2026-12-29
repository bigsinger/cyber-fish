// Exercise the same dispatch used by the device for both artwork variants.
// Keep only pixel guards and counters, never export the rendered artwork.
#include <algorithm>
#include <cassert>
#include <cstdio>
#include "pond.h"

int main() {
    static_assert(care::speciesCount==24 && care::colorCount==10 && pond::styleCount==9,
                  "update pose coverage");
    // 直接核对生成的十一张仿真图。每张首尾均留透明行，色板索引不能越界。
    static_assert(sizeof(shoal::marks)==11*128*80 && sizeof(shoal::tones)==11*192*4,
                  "reef atlas layout disagrees with the renderer");
    for(unsigned i=0;i<sizeof(shoal::marks);++i){
        unsigned row=i/128%80;
        assert(shoal::marks[i]<192);
        if(!row || row==79)assert(!shoal::marks[i]);
    }
    constexpr int guard=96*W;
    constexpr uint16_t sentinel=0xa55a;
    static uint16_t buffer[W*H+2*guard];
    canvas=buffer+guard;
    std::fill_n(buffer,W*H+2*guard,sentinel);
    auto intact=[=](uint16_t p){return p==sentinel;};
    unsigned total=0;
    for(int style=0;style<pond::styleCount;++style)
    for(int species=0;species<care::speciesCount;++species)
    for(int color=0;color<care::colorCount;++color) {
        care::Pet pet={};
        pet.species=species; pet.level=10;
        const float length=pond::petSize(pet);
        assert(length>0 && length<124);
        for(int i=0;i<80;++i) {
            const float phase=i*.31f;
            const float meal=i<40?-1.f:(i-40)*.025f;
#ifdef CHECK_POSE_INDEX
            // Only the first 14 species in the original four styles use the atlas.
            if(species<14 && style<4) {
                const auto pose=petatlas::selectPose(species,phase,meal);
                assert((unsigned)pose.pixel<99 && (unsigned)pose.hd<124);
                assert((unsigned)pose.next<124 && (unsigned)pose.fraction<256);
            }
#endif
            ascii::pal=&ascii::palettes[i%5];
            float x=120+sinf(float(i))*147, y=120+cosf(float(i))*150;
            if(i<=2) {
                // Fully visible first, then just outside the left and right edges.
                x=i==0?120.f:(i==1?-1.f:240.f);
                y=120.f;
                std::fill_n(canvas,W*H,sentinel);
            }
            pond::drawResident(species,color,style,x,y,length,cosf(i*.33f),
                               sinf(float(i))*.4f,phase,230,meal,i,i>2 && i%5==0);
            if(i==0) assert(!std::all_of(canvas,canvas+W*H,intact));
            if(i==1 || i==2) {
                // A missing x clip can wrap onto the opposite side on the next row.
                for(int row=0;row<H;++row) {
                    const auto opposite=canvas+row*W+(i==1?W-48:0);
                    assert(std::all_of(opposite,opposite+48,intact));
                }
            }
            assert(canvas[-1]==sentinel && canvas[W*H]==sentinel);
            ++total;
        }
        assert(std::all_of(buffer,canvas,intact));
        assert(std::all_of(canvas+W*H,canvas+W*H+guard,intact));
    }
    assert(total==172800);
    printf("OK %u pet poses, 9 styles, 24 species, 10 colors, edge guards intact",total);
#ifdef CHECK_POSE_INDEX
    printf(", original atlas indices checked");
#endif
    puts("");
}
