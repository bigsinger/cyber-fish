// 主动互动要立即给出对应的画面。用固件绘制函数验证，不使用固定图片替代。
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include "swim.h"
#include <cstdio>
#include <cassert>
#include <cstring>
using namespace pond;
static uint16_t pixels[W*H+2],base[W*H],neonPixels[W*H],still[W*H];
static void draw(){
    frame(pixels+1,0);
    assert(pixels[0]==0x5aa5&&pixels[W*H+1]==0x5aa5);
}
static int delta(unsigned a,unsigned b){
    int n=0;
    for(unsigned i=a*W;i<b*W;++i)if(still[i]!=pixels[1+i])++n;
    return n;
}
static void motion(){
    care::init();care::data.count=0;
    init(base,387,neonPixels);setScene(25);fade=1;autoPlay=false;
    bool lone=false,schoolAuto=false;
    for(unsigned i=0;i<120;++i){
        school={};visit(false);
        lone|=school.count==1;
        schoolAuto|=school.count>=11;
        school={};visit();
        assert(school.count>=11&&school.count<=15&&!school.near);
    }
    assert(lone&&schoolAuto);
    for(int s=0;s<styleCount;++s){
        style=s;
        school={};ascii::whale=-1;draw();
        memcpy(still,pixels+1,sizeof(still));
        ascii::whale=4.4f;draw();
        // 背部以上有喷雾。不同画风都应能看到身体和尾巴。
        assert(delta(0,36)>12&&delta(36,121)>220);
        ascii::whale=5.98f;draw();
        assert(delta(0,46)>20);
        ascii::whale=-1;visit();
        school.x=120+school.dir*50;
        draw();assert(delta(18,224)>280);
        for(int k=0;k<540&&school.count;++k)step(1.f/60);
        assert(!school.count);
    }
}
static void startled(){
    care::init();care::data.count=0;
    assert(care::add(2,0,"")&&care::add(18,0,"")&&care::add(20,0,""));
    init(base,231,neonPixels);autoPlay=false;
    group[0].x=92;group[1].x=148;
    for(int j=0;j<2;j++){
        group[j].vx=group[j].vy=0;
        group[j].y=group[j].home=70+84*j;
    }
    const Body coral=group[2];scare();
    for(int k=0;k<30;++k)step(1.f/60);
    assert(group[0].x<76&&group[1].x>160);
    assert(group[0].y>80&&group[1].y<144);
    assert(group[2].x==coral.x&&group[2].y==coral.y);
    for(int k=0;k<120;++k)step(1.f/60);
    assert(ascii::shake<=0);
    group[0].x=18;group[1].x=220;scare();
    assert(group[0].dir>0&&group[1].dir<0);
}
// 可选输出三帧 RGB565LE，供说明书使用。只固定初始位置，所有图形仍由正常渲染流程生成。
static void examples(const char *path){
    FILE *out=fopen(path,"wb");assert(out);
    care::init();care::data.count=0;
    assert(care::add(23,0,"")&&care::add(18,0,"")&&care::add(21,0,""));
    init(base,1523,neonPixels);setScene(25);style=0;autoPlay=false;fade=1;
    ascii::timeOfDay=21*3600;
    auto put=[](FILE *out){draw();assert(fwrite(pixels+1,sizeof(still),1,out)==1);};
    auto place=[](int i,float x,float y,int dir){
        Body &f=group[i];
        f.x=x;f.y=f.home=y;f.dir=dir;f.yaw=dir<0?pi:0;f.phase=.9f*i;
        f.vx=f.vy=f.pitch=0;f.length=petSize(care::data.tank[i]);
    };
    place(0,138,135,1);place(1,74,168,-1);place(2,67,111,1);
    seconds=ascii::whale=4.51f;put(out);
    ascii::whale=-1;
    place(0,94,53,1);place(1,179,158,-1);place(2,83,170,1);
    visit();school.x=49;school.y=110;school.dir=-1;school.kind=2;school.phase=28;
    school.length=22;school.count=15;put(out);
    school={};place(0,122,51,1);place(1,98,93,-1);place(2,141,150,1);
    scare();
    for(int j=0;j<26;++j)step(1.f/60);
    put(out);
    assert(!fclose(out));
}
int main(int argc,char **argv){
    pixels[0]=pixels[W*H+1]=0x5aa5;
    motion();startled();
    if(argc==2)examples(argv[1]);
    puts("PASS whale and two breaths, 9 styles, 120 shoals, fleeing and anchored residents");
}
