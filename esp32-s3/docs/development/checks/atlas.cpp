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
using namespace petatlas;

static uint16_t buffer[480*480+1024],compare[480*480];
static unsigned seed=12345;
static unsigned r(){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
static uint32_t maskHash=0,flatHash=0;
int main(){
    using clock=std::chrono::high_resolution_clock;
    auto st=clock::now();
    assert(prepare()&&prepare());
    printf("prepare %.1fms total %u bytes\n",std::chrono::duration<double,std::milli>(clock::now()-st).count(),unsigned(sizeof(Cache)));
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
