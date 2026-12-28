// 向 Node 输出带长度的测试帧。使用模拟鱼缸，无网络、硬件或个人数据。
// 使用和 S3 预览相同的元素容量与软件亮度。此测试不搭载全局点缀。
#define FISH_VIEWER 1
#include "motion.h"
namespace fishDecor {static void overlay(){}}
#include "spriteparts.h"
#include <cstdio>
#include <cassert>
static uint16_t pixels[W*H],base[W*H],neonPixels[W*H],atlas[themes::byteCount/2];
static notes::Book book;
static motion::Sample sample;

int main(int argc,char **argv){
    assert(argc==3);
    auto input=fopen(argv[1],"rb"),f=fopen(argv[2],"wb");
    assert(input&&f&&fread(atlas,sizeof(atlas),1,input)==1);fclose(input);
    for(auto p:live::parts){
        fwrite(p.data,1,p.size,f);
        for(unsigned i=p.size;i%4;i++)fputc(0,f);
    }
    themes::assets=atlas;
    care::init();
    assert(care::select(0xffffff));
    notes::init(&book,notes::defaults(),43,0);
    using namespace pond;
    init(base,124,neonPixels);autoPlay=false;
    widgets::config.mask=7;widgets::reading.temp=24;widgets::reading.code=3;
    ascii::timeOfDay=42000;widgets::date=612;widgets::weekday=2;
    uint32_t now=0;
    for(int bg=0;bg<sceneCount;++bg){
        if(retiredScene(bg))continue;
        setScene(bg);fade=1;frame(pixels,.04f);
        fwrite(base,1,sizeof(base),f);
        for(int k=0;k<styleCount;k++){
            style=k;mirror=k%2;brightness=k%3?100:73;
            for(int i=0;i<care::data.count;i++){
                care::data.tank[i].species=group[i].kind=(bg*7+i)%care::speciesCount;
                care::data.tank[i].color=(bg+i)%10;
            }
            if(k==0){visit();heartsLeft=3.4f;}
            if(k==2)treasureLeft=3.25f;
            if(action==CRUISE)start(bg%2?FEED:FISHING);
            if(k==4)notes::play(1,0,now-900,false);
            if(k==5)notes::stop();
            if(k==3)scare();
            if(k==6)ascii::whale=4.4f;
            if(k==7)showcase=22;
            if(k==8)showcase=0;
            now+=80;notes::tick(now,false);
            frame(pixels,.08f);
            unsigned n=motion::capture(sample,now);
            fwrite(&n,sizeof(n),1,f);fwrite(&sample,1,n,f);fwrite(pixels,1,sizeof(pixels),f);
        }
    }
    assert(fclose(f)==0);
    printf("packet %d bytes\n",motion::header);
}
