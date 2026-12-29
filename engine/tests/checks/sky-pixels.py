"""开发者终端运行 python -B sky-pixels.py，比较通用与 S3 星海的 RGB565 画面。"""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
CHECK = r"""
#include <algorithm>
#include <cmath>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include "pixels.h"
using std::max;
using std::min;

static bool noMemory;
static void *ps_malloc(size_t n){return noMemory?nullptr:malloc(n);}
static int bounded(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
static float unit(float x){return x<0?0:x>1?1:x;}
namespace widgets {
    struct { int pos[3]; } config;
    static bool on(int k){return config.pos[k]>=0;}
}
namespace pond { bool autoPlay; }
struct SkyFigure { const uint8_t dots[78]; const char *paths; uint8_t count; };
static const SkyFigure skyFigures[]={
// FIGURES
};
static int current;
struct { int extra,star,style; int count(){return 1;} } data;
static auto &view(){return data;}
static auto &skySet(int){return data;}
constexpr int Space=0;
static float now,starAt,meteorAt,glowUntil,effectAt[1];
static float t(){return now;}
static int action[1];
static bool quiz,burstActive,decor;
static bool hasDecor(){return decor;}
static bool skyMultiple(){return true;}
static void skyNext(){assert(false);}
static int rnd(int){return 0;}
static void shoot(int,int,int,int,bool){}
static void meteorRain(int){}
struct Trail { float born; int x,y,dir; bool huge; };
static Trail trails[28];
// 只比较字幕下层压暗。字形掩模渲染由两条路径复用。
static void drawSkyCaption(int,int,int){}
namespace reference {
#include "baseline.h"
}
#define CYBERBOX_S3 1
namespace board {
#include "boxsky.h"
}
static uint16_t ref[W*H],actual[W*H];
int main(int argc,char**){
    noMemory=argc>1;
    int frames=0;
    for(int fig=0;fig<88;fig++)for(int style=0;style<3;style++)for(int phase=0;phase<12;phase++){
        ++frames;
        data.star=fig;data.style=style;data.extra=phase&1;
        now=fig*60.f+style*15.f+phase*.43f;
        widgets::config.pos[0]=phase%3==0?-1:phase%6;
        widgets::config.pos[1]=-1;widgets::config.pos[2]=phase%4==0?2:-1;
        quiz=phase==2;burstActive=phase==7;decor=(phase&2)!=0;
        action[0]=phase<7?6:1;
        pond::autoPlay=true;effectAt[0]=now-phase*.43f;
        meteorAt=now+4;starAt=now+(phase==11?.12f:5.f);
        glowUntil=phase==4?now+1:now;
        for(int i=0;i<28;i++)trails[i]={now-((i*13+phase*5)%31)*.055f,
            i*47%240,i*131%240,(i&1)?-1:1,(i%4)==0};
        for(int i=0;i<W*H;i++)ref[i]=actual[i]=uint16_t((i*12347u+fig*13u+phase)*7879u);
        canvas=ref;reference::stars();reference::starText();
        canvas=actual;board::stars();board::starText();
        for(int i=0;i<W*H;i++)if(ref[i]!=actual[i]){
            printf("Mismatch %d %d %d at %d: %04x %04x\n",fig,style,phase,i,ref[i],actual[i]);
            return 1;
        }
    }
    printf("PASS %d RGB565 frames, cache=%d\n",frames,!noMemory);
}
"""


def main():
    cpp = os.environ.get("CXX") or next((shutil.which(name) for name in ("cl","g++","clang++")
                                        if shutil.which(name)),None)
    if not cpp:
        raise SystemExit("请在 C++ 开发环境运行")
    msvc = Path(cpp).stem.lower() in ("cl","clang-cl")
    text = (ROOT.parent/"docs/prototype/space.js").read_text("utf8")
    figures = json.loads(text.split("const figures=",1)[1].split(";",1)[0])
    assert len(figures)==88
    chart = []
    for dots,paths in figures:
        values = ",".join(str(v) for point in dots for v in point)
        chart.append('{{%s},"%s",%d},' % (values,paths,len(dots)))
    with tempfile.TemporaryDirectory(prefix="sky-pixels-") as folder:
        work = Path(folder)
        (work/"baseline.h").write_bytes((ROOT/"src/boxsky.h").read_bytes().replace(b"#pragma once",b""))
        (work/"check.cpp").write_bytes(CHECK.replace("// FIGURES","\n".join(chart)).encode())
        binary = work/("check.exe" if os.name=="nt" else "check")
        include = str(ROOT/"src")
        flags = (["/nologo","/utf-8","/std:c++14","/O2","/I"+include,"/Fe"+str(binary)] if msvc else
                 ["-std=c++14","-O2","-I",include,"-o",str(binary)])
        subprocess.run([cpp,*flags,"check.cpp"],cwd=work,check=True)
        subprocess.run([str(binary)],cwd=work,check=True)
        subprocess.run([str(binary),"fallback"],cwd=work,check=True)


if __name__=="__main__":
    main()
