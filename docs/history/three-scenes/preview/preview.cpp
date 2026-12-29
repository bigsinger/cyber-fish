// Host-side preview of the same frame renderer. Output: 240x240 RGB565LE.
#include <stdio.h>
#include <stdlib.h>
#include "../src/swim.h"
int main(int argc, char **argv) {
    if(argc<2) return 1;
    bool stress=argc>3;
    static uint16_t front[W*H],backing[W*H];
    FILE *out=stress?nullptr:fopen(argv[1],"wb");
    if(!stress && !out) return 2;
    pond::init(backing,0xf5e1a309);
    int count=argc>2?atoi(argv[2]):480;
    pond::autoPlay=stress;
    for(int i=0;i<count;i++){
        if(!stress){
            if(i==24) pond::visit();
            if(i==53) pond::start(pond::FEED);
            if(i==170) pond::setScene(1);
            if(i==201) pond::start(pond::FISHING);
            if(i==298) pond::visit();
            if(i==395) pond::setScene(2);
        }
        pond::frame(front,1/24.f);
        if(!stress && fwrite(front,sizeof(front),1,out)!=1)return 3;
        if(stress && i%1701==1590) pond::setScene((pond::scene+1)%3);
        for(auto &b:pond::group){
            if(!(b.x>=0 && b.x<=240 && b.y>=0 && b.y<240 && b.phase>=0 && b.phase<=50.f*pond::pi))return 4;
        }
    }
    printf("frames=%d visits=%u feed=%u bites=%u cast=%u\n",
        count,pond::visits,pond::feeds,pond::meals,pond::casts);
    if(out)fclose(out);
    if(stress && (!pond::visits||!pond::meals||!pond::casts))return 5;
    return 0;
}
