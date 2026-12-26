// 在构建目录中用同一段固件代码生成三组展示帧，保持设备存档不变。
#include "swim.h"
#include <cstdio>
#include <cassert>
#include <cstring>
static uint16_t target[W*H],backing[W*H],night[W*H];
static uint16_t pack[themes::byteCount/2];
// 草缸日夜保留预览底图中的绿叶和石头纹理。允许水草摇摆、浮游微粒与气泡影响少量像素。
static void garden(){
    using namespace pond;
    setScene(25);fade=1;canvas=target;
    static uint16_t start[W*H];
    const auto &im=habitat::plates[0];
    for(int k=0;k<3;++k){
        ascii::timeOfDay=(k==0?12:k==1?18:22)*3600;
        paintWater(target,0);
        int match=0,green=0,baseGreen=0;
        for(int p=0;p<W*H;++p){
            uint16_t pixel=im.rgb[im.ink[p]];
            if(pixel==target[p])++match;
            green+=(target[p]>>5)&63;
            baseGreen+=(pixel>>5)&63;
        }
        assert(match>W*H*9/10);
        assert(green>baseGreen*97/100 && green<baseGreen*103/100);
    }
    memcpy(start,target,sizeof(start));
    paintWater(target,1.25f);
    assert(memcmp(start,target,sizeof(start)));
    ascii::timeOfDay=-1;
}
int main(int argc,char**argv){
    if(argc!=2&&argc!=3)return 1;
    auto in=fopen(argv[1],"rb");
    if(!in||fread(pack,sizeof(pack),1,in)!=1)return 2;
    fclose(in);
    themes::assets=pack;
    FILE *out=argc==3?fopen(argv[2],"wb"):nullptr;
    if(argc==3&&!out)return 3;
    care::init();care::data.count=0;
    const int kinds[]={0,1,2,3,4,7,8,14,18};
    for(int k:kinds)assert(care::add(k,0,""));
    pond::init(backing,237,night);
    pond::autoPlay=false;
    garden();
    for(int s=0;s<pond::sceneCount;s++){
        if(pond::retiredScene(s))continue;
        pond::setScene(s);
        for(int a=0;a<pond::styleCount;a++){
            pond::style=a;
            pond::frame(target,.12f);
            assert(pond::scene==s && pond::style==a && care::data.count==9);
        }
    }
    if(out){
        const int pick[3][6]={{0,4,1,2,3,14},{17,8,2,15,16,14},{18,1,8,7,4,0}};
        const float x[]={62,176,53,141,80,183};
        const float y[]={68,79,126,125,177,186};
        const float sizes[]={56,49,38,56,54,40};
        care::data.count=6;
        ascii::timeOfDay=10*3600+8*60;
        for(int i=0;i<3;i++){
            if(i==2){
                // 固定日期和天气仅供桌面文档示意。
                widgets::select(widgets::Weather,0);
                widgets::select(widgets::Clock,1);
                widgets::select(widgets::Calendar,2);
                widgets::date=620;widgets::weekday=6;
                widgets::reading.temp=24;widgets::reading.code=2;
            }
            pond::setScene(25+i);
            pond::style=6+i;pond::fade=1;
            for(int j=0;j<6;j++){
                auto &f=pond::group[j];
                f.kind=care::data.tank[j].species=pick[i][j];
                f.length=sizes[j];
                f.x=x[j];f.y=y[j]-(i==2?24:0);
                f.pitch=(j%3-1)*.09f;
                f.yaw=j==0||j==2||j==4?0:pond::pi;
                f.phase=float(j)*1.33f;
            }
            pond::seconds=3.1f;
            pond::frame(target,0);
            if(fwrite(target,sizeof(target),1,out)!=1)return 4;
        }
        fclose(out);
    }
    puts("OK 27 scenes x 9 styles with nine residents");
}
