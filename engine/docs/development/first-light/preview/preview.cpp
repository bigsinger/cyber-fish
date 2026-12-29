// Host proof for the same pixel renderer used on the TFT. 24 fps RGB565 stream.
#include <stdio.h>
#include <stdlib.h>
#include "../src/motion.h"
int main(int argc, char** argv) {
    static uint16_t a[240*240], b[240*240];
    sea::init(a,b);
    if(argc<2) return 1;
    FILE *fp=fopen(argv[1],"wb");
    if(!fp) return 2;
    int count=argc>2?atoi(argv[2]):1;
    for(int i=0; i<count; ++i){
        float t=i/24.f;
        if(i==72) sea::feed(t);
        sea::frame(t);
        if(fwrite(a,sizeof(a),1,fp)!=1) return 3;
    }
    fclose(fp);
    return 0;
}
