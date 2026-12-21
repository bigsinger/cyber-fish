// 在内存副本运行与板端相同的启动处理，不写回主题包。
#define _CRT_SECURE_NO_WARNINGS
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include "pixels.h"
#include "themes.h"

using themes::detail::luma;
static uint16_t original[themes::byteCount/2],enhanced[themes::byteCount/2];
static int pauses;
static void pauseFrame(){++pauses;}

static int contrast(const uint16_t *p){
    int sum=0;
    for(int i=0;i<W*H;i++){
        if(i%W)sum+=abs(luma(p[i])-luma(p[i-1]));
        if(i>=W)sum+=abs(luma(p[i])-luma(p[i-W]));
    }
    return sum;
}

int main(int argc,char**argv){
    assert(argc==2);
    FILE *f=fopen(argv[1],"rb");
    assert(f && fread(original,sizeof(original),1,f)==1 && fgetc(f)==EOF);
    fclose(f);
    memcpy(enhanced,original,sizeof(original));
    themes::enhancePhotos(enhanced,pauseFrame);
    assert(pauses==8);
    int before=0,after=0,changed=0,total=0,drift=0,peak=0;
    for(int scene=0;scene<themes::count*2;scene++){
        auto *a=original+scene*W*H,*b=enhanced+scene*W*H;
        if(scene<themes::count||scene==themes::count+6){
            assert(memcmp(a,b,W*H*2)==0);
            continue;
        }
        before+=contrast(a);after+=contrast(b);total+=W*H;
        for(int i=0;i<W*H;i++){
            if(a[i]==b[i])continue;
            ++changed;
            const int v=luma(a[i]),t=luma(b[i]);
            assert(v>=40 && v<=228 && i%W && i%W<W-1 && i>=W && i<W*(H-1));
            int lo=v,hi=v;
            for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
                const int q=luma(a[i+y*W+x]);
                if(q<lo)lo=q;
                if(q>hi)hi=q;
            }
            assert(t>=lo && t<=hi);
            const int step=(b[i]>>11)-(a[i]>>11);
            assert(abs(step)<=2 && ((b[i]>>5)&63)-((a[i]>>5)&63)==2*step);
            assert((b[i]&31)-(a[i]&31)==step);
            drift+=t-v;
            if(abs(t-v)>peak)peak=abs(t-v);
        }
    }
    assert(changed>0 && after>before && abs(drift)<total && peak<=17);
    printf("OK 9 pixel scenes + prism unchanged, %d/%d pixels adjusted, adjacent luma contrast %+.2f%%, mean shift %+.3f, peak %d, no local overshoot\n",
           changed,total,100.*(after-before)/before,double(drift)/total,peak);
}
