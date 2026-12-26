// 在主机上用实机绘制函数验证固着伙伴、转身、投喂和金龙鱼体型。
#include "swim.h"
#include <cstdio>
#include <initializer_list>
#include <cassert>
#include <cstring>
static uint16_t screen[W*H],backing[W*H],night[W*H];
int main(int argc,char **argv){
    using namespace pond;
    care::init();care::data.count=0;
    for(int k:{23,21,11,22,20})assert(care::add(k,0,""));
    init(backing,237,night);autoPlay=false;setScene(25);fade=1;
    assert(canCast()&&petSize(care::data.tank[0])==106);
    care::data.tank[0].level=10;
    assert(petSize(care::data.tank[0])>123 && petSize(care::data.tank[0])<124);
    const float x[]={125,70,178,47,187},y[]={63,117,128,199,203};
    for(int i=0;i<5;i++){
        auto &f=group[i];f.x=x[i];f.y=y[i];f.home=y[i];f.phase=i*.67f;
        f.length=petSize(care::data.tank[i]);f.yaw=i==2?pi:0;
    }
    frame(screen,0);
    if(argc==3){
        FILE *out=fopen(argv[2],"wb");assert(out);
        assert(fwrite(screen,sizeof(screen),1,out)==1);fclose(out);
    }
    for(int i=3;i<5;i++){
        unsigned before=meals;
        start(FEED);food[0]={group[i].x,group[i].y,0,0,true};
        step(.017f);
        assert(meals>before&&!food[0].active);
        for(int j=0;j<800;j++)step(.017f);
    }
    scare();
    for(int j=0;j<100;++j)step(.017f);
    for(int i=3;i<5;i++)assert(group[i].x==x[i]&&group[i].y==y[i]);
    care::data.count=0;
    for(int i=0;i<9;++i)assert(care::add(i%2?20:22,0,""));
    init(backing,241,night);setScene(25);fade=1;
    for(int i=0;i<9;++i)for(int j=0;j<i;++j)
        assert(group[i].x!=group[j].x||fabsf(group[i].y-group[j].y)>30);
    puts("OK garden, large arowana, feeding, 9 stationary residents");
}
