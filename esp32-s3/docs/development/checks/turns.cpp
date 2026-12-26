// 用固件的 RGB565 绘图函数验证转身。可选参数是原始帧输出路径。
// 输出首帧为封面，其后 160 帧为 25 fps 的循环演示。轨迹固定，便于对比绘制结果。
#include "swim.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

static uint16_t screen[W*H], base[W*H], night[W*H], waterOnly[W*H];

int main(int argc,char **argv){
    using namespace pond;
    care::init();
    care::data.count=0;
    for(int k:{23,21,18})assert(care::add(k,0,""));
    init(base,237,night);
    autoPlay=false;setScene(28);fade=1;style=0;
    unsigned count=care::data.count;
    care::data.count=0;
    frame(waterOnly,0);
    care::data.count=count;
    // 金龙鱼始终在画面的上半部。迎面时保留厚度，侧面时完整展现鱼身。
    auto span=[](){
        int lo=W,hi=-1,ink=0;
        for(int y=40;y<126;y++)
            for(int x=0;x<W;x++){
                int i=y*W+x;
                if(screen[i]==waterOnly[i])continue;
                if(x<lo)lo=x;
                if(x>hi)hi=x;
                ++ink;
            }
        assert(ink>100);
        return hi-lo+1;
    };
    FILE *out=argc>1?fopen(argv[1],"wb"):nullptr;
    assert(argc==1||out);
    auto render=[&](){
        frame(screen,0);
        if(out)assert(fwrite(screen,sizeof(screen),1,out)==1);
        return span();
    };
    const float pos[][2]={{126,91},{170,163},{60,183}};
    for(int i=0;i<3;++i){
        Body &f=group[i];
        f.x=pos[i][0];f.y=pos[i][1];f.phase=1.45f*i;f.pitch=0;
        f.yaw=i==1?pi:0;f.length=i?petSize(care::data.tank[i]):123;
    }
    int side=render();
    assert(side>100);
    for(int j=0;j<160;++j){
        float t=2*pi*j/160.f;
        for(int i=0;i<3;++i){
            Body &f=group[i];
            float p=t+(i==1?2.55f:i==2?-1.1f:0.f);
            f.x=120+(i?76:53)*sinf(p);
            f.y=(i==0?86.f:i==1?154.f:197.f)+7*sinf(2*p);
            f.yaw=.5f*pi*(1.f-limit(cosf(p)/.54f,-1,1));
            f.turningLeft=sinf(p)>0;
            f.phase=(i?6:4)*p;f.pitch=.06f*cosf(2*p);
        }
        int width=render();
        if(j==40||j==120)assert(width>=12&&width<side*.7f);
        if(j==0||j==80)assert(width>100);
    }
    if(out)fclose(out);
    puts("OK ocean turns: 160 frames, both side views and head-on thickness");
}
