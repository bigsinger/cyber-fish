#include "paneltone.h"
#include <cassert>
#include <cstdio>
int main(){
    uint16_t src[65536],out[65536];
    for(unsigned i=0;i<65536;i++)src[i]=i;
    panel::Tone t;
    for(int percent=20;percent<=100;percent++){
        unsigned gain=percent*256/100;
        for(int swap=0;swap<2;swap++){
            t.prepare(percent,swap!=0);
            t.copy(out,src,65536);
            for(unsigned p=0;p<65536;p++){
                auto dim=[&](unsigned x){return (x*gain+128)>>8;};
                unsigned expected=(dim(p>>11)<<11)|(dim((p>>5)&63)<<5)|dim(p&31);
                if(swap)expected=(expected>>8)|((expected&255)<<8);
                assert(out[p]==expected);
            }
        }
    }
    puts("PASS 65536 RGB565 colours x 81 brightness settings x 2 byte orders");
}
