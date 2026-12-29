// 用固件的 RGB565 绘图函数验证转身。可选参数是原始帧输出路径。
// 输出首帧为封面，其后 480 帧为 20 fps 的循环演示。轨迹固定，便于对比绘制结果。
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
    autoPlay=false;setScene(25);fade=1;style=0;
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
        // 与同一时刻的空缸比较，避免把移动的水光误当成鱼。
        unsigned count=care::data.count;
        care::data.count=0;
        frame(waterOnly,0);
        care::data.count=count;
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
    // 24 秒一轮，金龙鱼的平均横速约为 5.7 像素/秒，每次掉头约 2.2 秒。
    for(int j=0;j<480;++j){
        float t=2*pi*j/480.f;
        seconds=j*.05f;
        for(int i=0;i<3;++i){
            Body &f=group[i];
            float p=t*(i?2:1)+(i==1?2.55f:i==2?-1.1f:0.f);
            f.x=120+(i?76:34)*sinf(p);
            f.y=(i==0?86.f:i==1?154.f:197.f)+7*sinf(2*p);
            float u=limit(cosf(p)/.28f,-1,1);
            f.yaw=.5f*pi*(1.f-u*(1.23f-.23f*u*u));
            f.turningLeft=sinf(p)>0;
            f.phase=(i?10:8)*p;f.pitch=.052f*cosf(2*p);
        }
        int width=render();
        if(j==120||j==360)assert(width>=12&&width<side*.7f);
        if(j==0||j==240)assert(width>100);
    }
    if(out)fclose(out);
    puts("OK garden turns: 480 frames, both side views and head-on thickness");
}
