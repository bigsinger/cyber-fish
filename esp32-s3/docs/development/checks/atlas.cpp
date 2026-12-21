// 只对已准备本地图集的版本运行，不包含素材本身。
#include <cstdio>
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstring>
#include <cstdlib>
#define __wasm__ 1
#include "pixels.h"
#include "petart.h"
#include "reef.h"
using namespace petatlas;

static uint16_t buffer[480*480+1024],compare[480*480];
static unsigned seed=12345;
static unsigned r(){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
static uint32_t maskHash=0,flatHash=0;
static int luma(uint16_t p){return (((p>>11)*76*8+((p>>5)&63)*151*4+(p&31)*29*8)+128)/256;}
// 比较初始尺寸下单次双线性、四象限和 8×8 参考采样。使用同一份未调色的
// 素材，只测纹理缩小时的亮度绝对误差，不把提亮或换色算作清晰度收益。
static void checkReduction(){
 const int lengths[]={54,44,30,54,43,41,46,51,38,36,34,45,53,34,31};
 double allSingle=0,allMulti=0;
 for(int i:{1,2,5,6,9,13,14}){
    int span=i==14?112:hdMetrics[i].span;
    float scale=float(lengths[i])/span;
    int h=i==14?80:64;
    static uint32_t colors[192];
    static uint8_t alpha[192];
    auto src=i==14?shoal::marks:cache->atlas+plane*i+stride+1;
    for(int n=0;n<(i==14?192:96);n++){
       unsigned packed=i==14?shoal::tones[n]:photoInk[i*960+n];
       colors[n]=spread(packed&65535);
       alpha[n]=i==14?(packed>>16):(n?255:0);
    }
    auto lum=[&](unsigned c,unsigned cover){
        if(cover<32)c+=spread(0x0289)*(32-cover);
        c+=(16u<<21)|(16u<<10)|16u;
        return luma(((c>>15)&0xf800)|((c>>10)&0x7e0)|((c>>5)&31));
    };
    // 以 8 位小数表示纹素坐标，按原有 32 份双线性权重计算参考色。
    auto ref=[&](int u,int v){
        auto ix=(u-124)>>8,iy=(v-124)>>8;
        if(ix<0 || iy<0 || ix>=127 || iy>=h-1)return lum(0,0);
        const int width=i==14?128:stride;
        auto p=src+iy*width+ix;
        const int fx=((u-124)>>3)&31,fy=((v-124)>>3)&31,wd=(fx*fy+16)>>5,wb=fx-wd,wc=fy-wd,wa=32-fy-wb;
        unsigned color=0,cover=0;
        auto add=[&](int q,int w){unsigned a=(alpha[q]*w+128)>>8;cover+=a;color+=colors[q]*a;};
        add(*p,wa);add(p[1],wb);add(p[width],wc);add(p[width+1],wd);
        return lum(color,cover);
    };
    unsigned count=0;
    smallpet::Footprint fp;
    fp.reduce(scale,scale);
    double old=0,now=0;
    for(int v=3*256;v<(h-3)*256;v+=103)for(int u=3*256;u<125*256;u+=119){
        int total=0;
        for(int a=-7;a<=7;a+=2)for(int b=-7;b<=7;b+=2)total+=ref(u+int(a*16/scale),v+int(b*16/scale));
        double target=total/64.;
        auto one=ref(u,v);
        unsigned s,c;
        if(i==14)fp.filter<128,80,false>(src,colors,alpha,u,v,s,c);
        else fp.filter<stride,64,true>(src,colors,nullptr,u,v,s,c);
        int multi=lum(s,c);
        if(target==luma(0x0289)&&!c)continue;
        old+=std::abs(one-target);now+=std::abs(multi-target);count++;
    }
    printf("kind %d count %u single %.2f four %.2f gain %.2f%%\n",i,count,old/count,now/count,100.-100.*now/old);
    assert(count>0 && now<old*.65);
    allSingle+=old;allMulti+=now;
 }
 printf("Total absolute luma error %.4f -> %.4f, reduction %.3f%%\n",allSingle,allMulti,100.-100.*allMulti/allSingle);
}

int main(){
    using clock=std::chrono::high_resolution_clock;
    auto st=clock::now();
    assert(prepare()&&prepare());
    printf("prepare %.1fms total %u bytes\n",std::chrono::duration<double,std::milli>(clock::now()-st).count(),unsigned(sizeof(Cache)));
    checkReduction();
    canvas=buffer+512;
    const auto *frozen=cache;
    unsigned checks=0,visible=0,edges=0,wraps=0;
    for(int k=0;k<14;++k){
      const int first=hdFirst[k],stop=hdFirst[k+1];
      for(int i=0;i<20000;++i){
        for(float meal : {-1.f,i*.00005f}){
          auto p=selectPose(k,i*.031f,meal);
          assert(p.hd>=first&&p.hd<stop&&p.next==nextFrame(k,p.hd));
        }
      }
      for(int i=first;i<stop;++i){
        int cycleStart=first,cycleLength=k<5?8:3;
        if(stop-first==18){
          if(i>=first+15)cycleStart+=15;
          else if(i>=first+3){cycleStart+=3;cycleLength=12;}
        }else if(stop-first==6&&i>=first+3)cycleStart+=3;
        int next=cycleStart+(i-cycleStart+1)%cycleLength;
        assert(next==nextFrame(k,i));
        edges++;wraps+=next==cycleStart;
        for(int frac=0;frac<=256;frac++){
          Pose p={0,i,next,frac,0};
          Surface s;s.pose(p);
          Photo a;a.init(k,frac%10,p);
          Photo b=a;b.map=nullptr;memset(b.visible,0xff,sizeof b.visible);
          for(int y=0;y<64;y++)for(int x=0;x<128;x++){
            int u=(x<<8)+((frac*17+x*73-y*5)&255);
            int v=(y<<8)+((frac*37+y*23-x*11)&255);
            bool ok=(a.visible[y>>2]&(1u<<(x>>2)))!=0;
            checks++;visible+=ok;
            s.displace(u,v);
            canvas[0]=canvas[1]=uint16_t(r());
            if(ok)a.sample(0,0,u,v,255);
            b.sample(1,0,u,v,255);
            if(canvas[0]!=canvas[1]){
                printf("bad: kind %d pose %d next %d frac %d x%d y%d\n",k,i,next,frac,x,y);return 3;
            }
            maskHash=maskHash*16777619u+canvas[0];flatHash=flatHash*16777619u+canvas[1];
          }
        }
      }
      printf("species %d hash %08x/%08x\n",k,maskHash,flatHash);fflush(stdout);
    }
    printf("%u pose transitions, %u wraps. %u visible of %u, skipped %.1f%%\n",edges,wraps,visible,checks,100.-100.*visible/checks);
    assert(cache==frozen);
    int runs=0;
    // 用预览器同一套宽度切换逻辑做越界哨兵检查。
    for(int side : {240,480}){
      retina::hi=side==480;
      std::fill_n(buffer,480*480+1024,0xa55a);
      for(int k=0;k<14;k++){
        int first=hdFirst[k],stop=hdFirst[k+1];
        for(int i=first;i<stop;i++)for(int next : {nextFrame(k,i),i+1==stop?first:i+1}){
          for(int f=0;f<=256;f+=16){
            Pose p={0,i,next,f,0};
            uint32_t saved[16];
            memcpy(saved,cache->visible[i],64);
            float x=(int(r()%(side+160))-80)*.995f,y=(int(r()%(side+160))-80)*.996f;
            float len=(side/240)*(r()%72+21),yaw=cosf(.016f*f+i),pitch=sinf(i+f)*.49f;
            int alpha=f%32?255:192;
            for(int z=0;z<2;z++){
              std::fill_n(canvas,side*side,0xa450);
              draw<0>(k,i%10,x,y,len,yaw,pitch,.1f,alpha,p);
              if(!z){memcpy(compare,canvas,side*side*2);memset(cache->visible[i],0xff,64);}
              else assert(!memcmp(compare,canvas,side*side*2));
            }
            memcpy(cache->visible[i],saved,64);
            for(int g=0;g<512;g++)assert(buffer[g]==0xa55a&&canvas[side*side+g]==0xa55a);
            runs++;
          }
        }
      }
    }
    printf("A/B comparison for %d whole frames at 240/480px passed.\n",runs);
}
