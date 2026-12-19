// Sweep the pet renderers with the same range of poses and clipping
// cases used in development. Keep only guard values and counters.
#include <cassert>
#include <cstdio>
#include "pond.h"

int main() {
    static uint16_t buffer[W*H+2];
    canvas=buffer+1;
    buffer[0]=0xa55a;
    buffer[W*H+1]=0x5aa5;
    unsigned total=0;
#ifdef CHECK_ASCII
    constexpr int styleCount=5;
#else
    constexpr int styleCount=4;
#endif
    for(int style=0;style<styleCount;++style) for(int species=0;species<14;++species)
    for(int color=0;color<10;++color) {
        care::Pet pet={};
        pet.species=species;pet.level=10;
        const float length=pond::petSize(pet);
        for(int i=0;i<80;++i) {
            const float phase=i*.31f;
            const float meal=i<40?-1.f:(i-40)*.025f;
#ifdef CHECK_POSE_INDEX
            const auto pose=petatlas::selectPose(species,phase,meal);
            assert((unsigned)pose.pixel<99 && (unsigned)pose.hd<124);
            assert((unsigned)pose.next<124 && (unsigned)pose.fraction<256);
#endif
#ifdef CHECK_ASCII
            if(style==4) {
                ascii::pal=&ascii::palettes[i%5];
                ascii::fish(species,color,130+sinf(float(i))*120,120+cosf(float(i))*150,
                            length,cosf(i*.33f),sinf(float(i))*.4f,phase,230,meal,i,i%5==0);
            } else
#endif
            paintPet(species,color,style,130+sinf(float(i))*120,120+cosf(float(i))*150,
                     length,cosf(i*.33f),sinf(float(i))*.4f,phase,230,meal);
            assert(buffer[0]==0xa55a && buffer[W*H+1]==0x5aa5);
            ++total;
        }
    }
    printf("OK %u pet poses, edge guards intact",total);
#ifdef CHECK_POSE_INDEX
    printf(", atlas indices checked");
#endif
    puts("");
}
