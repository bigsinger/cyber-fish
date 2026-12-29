// 桌面对比 S3 的 RGB565 绘制结果。对旧、新两版使用相同的编译器、图集和测试文件。
// 先用同一份 aquarium.zip 里的「鱼群图集.bin.gz」解压出二进制 sprites，
// -I 指向本目录、对应版本 src 和生成 packedart.h 的目录，打开优化但禁用快速浮点。
// 例：cl /std:c++14 /utf-8 /O2 /fp:strict /I%CHECK% /I%SRC% /I%GEN% %CHECK%\check.cpp
// 在临时目录分别运行 check.exe sprites before.txt 和 check.exe sprites after.txt，逐行比对。
// 模式 0～6 为随机图层、金龙鱼平游、转身、海底小镇复用、小丑鱼转身、灯鱼鱼群、
// 金龙鱼在边缘俯冲。各组 5,000 次绘制，校验每帧的全部 240×240 像素。
#define CYBERBOX_S3 1
#define CONFIG_IDF_TARGET_ESP32S3 1
#define CYBER_S3_BANK 1
#include <cstdio>
#include <cstdlib>
#include "esp_heap_caps.h"
#include "reef.h"
#include "fishbody.h"
#include "petart.h"
#include "natural.h"

static uint16_t pixels[W*H];
alignas(4) static uint8_t sprites[packedArt::rawSize];
static unsigned rng=1;
inline unsigned rnd(){return (rng=rng*1664525u+1013904223u);}
inline float randomf(){return (rnd()>>12)*(1.f/1048576.f);}

int main(int argc,char**argv){
    if(argc!=3)return 1;
    FILE *in=fopen(argv[1],"rb");
    if(!in||!fread(sprites,sizeof sprites,1,in)||fgetc(in)!=EOF)return 2;
    fclose(in);
    packedArt::bind(sprites);
    if(!petatlas::prepare())return 3;
    canvas=pixels;
    FILE *out=fopen(argv[2],"wb");
    if(!out)return 4;
    constexpr int n=5000;
    for(int mode=0;mode<7;mode++){
        for(int a=0;a<n;a++){
            if(mode==0)for(auto &v:pixels)v=uint16_t(rnd()>>16);
            int k=mode==0?rnd()%24:mode<=2?23:mode==3?22:mode==4?18:2;
            int style=k>=20&&mode==0?rnd()%9:0;
            int col=mode==0?rnd()%10:0;
            float len=mode==0?12+randomf()*163:k==23?116:k==22?87:k==18?55:22;
            float phase=6.283f*randomf(),pitch=(2*randomf()-1)*(mode==0?.75f:.24f);
            float x=mode==0?randomf()*300-30:120,y=mode==0?randomf()*300-30:120;
            int alpha=(mode==0&&rnd()%2)?rnd()%256:255;
            float f=mode==1||mode==3||mode==5?(a&1?1.f:-1.f):cosf(6.28f*randomf());
            float bite=randomf();
            if(mode==6){
                k=23;col=rnd()%10;
                len=32+randomf()*208;
                x=randomf()*390-75;y=randomf()*390-75;
                pitch=(randomf()-.5f)*3.14159f;
                if(a%3)f=a&1?1.f:-1.f;
            }
            auto side=[&](float x,float y,float f,float p,int alpha){
                if(k>=14||k==11)shoal::animal(k,col,x,y,len,f,p,phase,alpha,bite,style);
                else paintPet(k,col,style,x,y,len,f,p,phase,alpha,bite);
            };
            if(mode==5)paintFish(k,x,y,len,f,pitch,phase,alpha);
            else if(!fishbody::project(side,k,style,x,y,len,f,pitch,phase,alpha,a%2))side(x,y,f,pitch,alpha);
            unsigned hash=0;
            for(auto v:pixels)hash=hash*16777619u+v;
            if(fprintf(out,"%d %d %d %08x\n",mode,a,k,hash)<0)return 5;
        }
    }
    return fclose(out)?6:0;
}
