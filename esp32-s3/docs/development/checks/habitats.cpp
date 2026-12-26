// 在构建目录中用同一段固件代码生成三组展示帧，保持设备存档不变。
#include "swim.h"
#include <cstdio>
#include <cassert>
#include <cstring>
static uint16_t target[W*H],backing[W*H],night[W*H];
static uint16_t pack[themes::byteCount/2];
// 两列交叉行波照亮海面，投射光进入水中后逐渐消散，深水保持原色。
static void clearOcean(){
    using namespace pond;
    setScene(28);fade=1;canvas=target;
    static uint16_t start[W*H];
    paintWater(target,0);
    memcpy(start,target,sizeof(start));
    paintWater(target,1.f/32);
    int changed=0;
    for(int p=0;p<W*H;++p){
        int delta=int((target[p]>>5)&63)-int((start[p]>>5)&63);
        assert(delta>=-4&&delta<=4);
        if(start[p]!=target[p])++changed;
    }
    assert(changed>0&&changed<W*12);
    paintWater(target,1.25f);
    // 海面有低对比度起伏，水体随深度变暗，不能退回每行只有一种蓝的色带。
    int surface=0,deep=0,texture=0,crests=0,light=0;
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){
        int p=y*W+x;
        unsigned px=target[p],r=px>>11,g=px>>5&63,b=px&31;
        assert(b>r && b<30 && g<49);
        if(y<42){surface+=b;if(x&&target[p-1]!=px)++texture;}
        if(y>=H-42)deep+=b;
        if(y>=168)assert(px==backdropAt(28,nullptr,p));
        if(start[p]!=px){
            if(y<48)++crests;
            else ++light;
        }
    }
    assert(surface>deep+W*42*4 && texture>W*3);
    assert(crests>W*6 && light>W*2);
    // 与固件两个小时的场景时钟同周期，回卷不会跳帧。
    paintWater(target,7200.f);
    assert(!memcmp(start,target,sizeof(start)));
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
    clearOcean();
    for(int s=0;s<pond::sceneCount;s++){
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
    puts("OK 29 scenes x 9 styles with nine residents");
}
