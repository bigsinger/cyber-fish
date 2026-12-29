"""离线逐像素对照。请在 C++ 开发者命令行运行 python tests/checks/overlay.py。"""
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "src"

# 仅替换图库读入与 PSRAM 分配。优化路径从当前源码提取，基线沿用原来的
# 逐点采样、透明色判断及整数除法。每次重置背景和首尾哨兵后比较整个缓冲区。
HARNESS = r"""
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <vector>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#include "pixels.h"
#include "festspan.h"
// 和 boxarchive.cpp 一样，只模拟当前场景编号，其余选择逻辑从固件头文件提取。
namespace packages {constexpr uint8_t sceneMode=9;}
using std::min;
using std::max;
using std::abs;
struct Image { unsigned short w,h; std::vector<uint16_t> pixels; };
struct Archive {Image images[180];} archive, *art=&archive;
struct {int fest;} data;
static uint16_t *picture(unsigned id){return art->images[id].pixels.data();}
static bool allowCache=false;
#define CYBERBOX_S3 1
static void *ps_malloc(size_t bytes){return allowCache?malloc(bytes):nullptr;}
#include "boxspans.h"
static void *ps_calloc(size_t n,size_t size){
    static FestivalSpans cache{};
    assert(n==1 && size==sizeof(cache));
    return allowCache?&cache:nullptr;
}
// PROP_DATA
static Selection &decor(){static Selection state{}; return state;}
static float flashAt=-8;
static float t(){return 0;}
static int lit=-1;
// 静态图集不释放资源。此处仅渲染蛋糕，误入动态点缀分支应立即失败。
static void dropProp(int){}
static void livingProp(int,int,int,float,float){assert(false);}
static bool propCommand(unsigned op,unsigned a,unsigned b,int m=Space){
    switch(op){
    // PROP_COMMAND
    default:return false;
    }
    return true;
}
// DRAW

constexpr int N=W*H,pad=512;
static uint16_t seed[N+2*pad],ref[N+2*pad],test[N+2*pad];
template<class A,class B> void compare(const char *what,int i,A baseline,B actual){
    memcpy(ref,seed,sizeof(seed));memcpy(test,seed,sizeof(seed));
    canvas=ref+pad;baseline();
    canvas=test+pad;actual();
    for(int k=0;k<N+2*pad;k++)if(ref[k]!=test[k]){
        fprintf(stderr,"%s #%d offset=%d expected=%04x actual=%04x\n",what,i,k-pad,ref[k],test[k]);
        exit(1);
    }
}
static void originalSprite(int id,int cx,int cy,int w,int h,int alpha){
    const Image &im=art->images[id];
    if(!w)w=im.w;
    if(!h)h=(w*im.h+im.w/2)/im.w;
    if(!h)return;
    int dx=im.w*65536/w,dy=im.h*65536/h;
    for(int y=0,v=dy/2;y<h;y++,v+=dy)for(int x=0,u=dx/2;x<w;x++,u+=dx){
        uint16_t c=im.pixels[(v>>16)*im.w+(u>>16)];
        if(c!=0xf81f)blend(cx-w/2+x,cy-h/2+y,c,alpha);
    }
}
static void originalLine(int x,int y,int X,int Y,uint16_t c,int a){
    int dx=X-x,dy=Y-y,n=max(abs(dx),abs(dy));
    if(!n){blend(x,y,c,a);return;}
    for(int k=0;k<=n;k++)blend(x+k*dx/n,y+k*dy/n,c,a);
}
int main(){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
#endif
    for(int k=0;k<N+2*pad;k++)seed[k]=uint16_t(k*31421+7);
    for(int id:{0,38,39,40,41,42,43,44,45,46,47,48,50,134,140,144,145,146}){
        Image &im=art->images[id];
        assert(fread(&im.w,2,1,stdin)==1&&fread(&im.h,2,1,stdin)==1);
        im.pixels.resize(im.w*im.h);
        assert(fread(picture(id),2,im.pixels.size(),stdin)==im.pixels.size());
    }
    // 真实点缀指令，检查三款蛋糕的插入、互斥、上限、触摸命中和拖至角落。
    assert(!propCommand(8,propCount,1));
    for(int id:{8,6,7})assert(propCommand(8,id,1));
    assert(decor().num==3);
    for(int id:{0,32,40,41,42,43})assert(propCommand(8,id,1));
    assert(decor().num==9&&!propCommand(8,1,1));
    for(int i=5;i<9;++i){
        const unsigned id=decor().props[i].k;
        assert(propCommand(9,id,0));
        assert(decor().props[i].x==propBounds[id].x&&decor().props[i].y==propBounds[id].y);
    }
    assert(decor().props[0].x==propBounds[8].x); // 星空左边槽位不足时向内收
    assert(propCommand(8,0,2)&&!decor().num);
    for(int id:{6,7,8}){
        const auto &im=art->images[144+id-6];
        const int r=propBounds[id].x, h=propBounds[id].y;
        assert(im.w==propWidths[id] && im.h==im.w);
        assert(propCommand(8,id,1)&&propCommand(8,id,1)&&decor().num==1);
        assert(!propCommand(9,id,240));
        for(int edge:{0,239}){
            assert(propCommand(9,id,257*edge));
            const int x=edge?W-r:r, y=edge?H-h:h, side=edge?-1:1;
            assert(decor().props[0].x==x && decor().props[0].y==y);
            // 取下层蛋糕朝屏内的边缘，避开蜡烛和透明边距。
            assert(!tapProp(x+side*(r+1),y+7) && tapProp(x+side*r,y+7) && lit==id);
            for(bool sky:{false,true}){
                memcpy(test,seed,sizeof(test));canvas=test+pad;
                props(.125f,sky);
                assert(memcmp(test,seed,2*pad)==0);
                assert(memcmp(test+N+pad,seed+N+pad,2*pad)==0);
                int changed=0;
                for(int i=0;i<N;i++)changed+=canvas[i]!=seed[i+pad];
                assert(changed>r*r);
            }
        }
        assert(propCommand(8,id,0)&&!decor().num);
    }
    printf("PASS cake commands, drag, touch, and clipped rendering\n");
    int festivals=0,sprites=0,lines=0;
    // 首次分配失败后重试。同 ID 连续切换星海与普通模式，并让图块重新分配。
    FestivalSpans spans{};
    for(int id:{44,45,46,47,48,44}){
        data.fest=id-43;
        const auto &im=art->images[id];
        assert(im.w==W&&im.h==H);
        for(bool sky:{false,true,true,false}){
            ++festivals;
            int alpha=sky?125:255;
            compare("spans",festivals,[&]{originalSprite(id,120,120,0,0,alpha);},
                [&]{assert(spans.draw(id,picture(id),sky));});
            float time=festivals*.375f;
            compare("festival",festivals,[&]{
                originalSprite(id,120,120,0,0,alpha);
                for(int i=0;i<16;i++){
                    int x=(i*131+int(6*sinf(i+time))+W)%W,y=int(time*(7+i%8)+i*121)%H;
                    dot(x,y,i%3==0,data.fest==2?65535:rgb(255,211,90),sky?76:152);
                }
            },[&]{festival(time,sky);});
            allowCache=true;
            auto copy=im.pixels;copy.swap(art->images[id].pixels);
        }
        printf("festival %d: %u spans\n",id,spans.n);
    }
    // 512 段可命中，513 段必须无副作用地回退，同一 ID 再次调用也要安全。
    std::vector<uint16_t> bands(N,0xf81f);
    for(int i=0;i<512;i++)bands[2*i]=0x399f;
    compare("limit",512,[&]{for(int i=0;i<512;i++)canvas[2*i]=0x399f;},
        [&]{assert(spans.draw(100,bands.data(),false));});
    bands[1024]=1;
    for(bool sky:{false,true})compare("limit",513,[]{},
        [&]{assert(!spans.draw(101,bands.data(),sky));});
    const int centers[][2]={{120,120},{0,0},{239,239},{0,239},{239,0},{-21,67},{257,102},{110,-13},{78,273},{-400,500}};
    const int sizes[][2]={{0,0},{1,1},{13,0},{39,0},{42,0},{45,0},{78,0},{79,81},{241,177},{319,321}};
    for(int id:{0,38,39,40,41,42,43,44,50,134,140,144,145,146})for(auto &p:centers)for(auto &s:sizes)
        for(int alpha:{255,125,174}){
            compare("sprite",++sprites,[&]{originalSprite(id,p[0],p[1],s[0],s[1],alpha);},
                [&]{sprite(id,p[0],p[1],s[0],s[1],0,false,0,alpha);});
        }
    const int steps[]={-321,-239,-121,-53,-14,-7,-4,-3,-2,-1,0,1,2,3,4,7,14,53,121,239,321};
    for(auto &p:centers)for(int dx:steps)for(int dy:steps)for(int alpha:{103,255}){
        int x=p[0],y=p[1];
        compare("line",++lines,[&]{originalLine(x,y,x+dx,y+dy,0xfbce,alpha);},
            [&]{line(x,y,x+dx,y+dy,0xfbce,alpha);});
    }
    printf("PASS %d festival pairs, %d sprite cases, %d lines\n",festivals,sprites,lines);
}
"""


def main():
    compiler = os.getenv("CXX") or shutil.which("cl") or shutil.which("g++") or "clang++"
    text = (SRC / "boxdraw.h").read_text("utf-8")
    for name in ("boxsprite.h", "boxstatic.h"):
        text = text.replace(f'#include "{name}"', (SRC / name).read_text("utf-8"))
    game = (SRC / "boxgame.h").read_text("utf-8")
    harness = HARNESS.replace("// PROP_DATA", game[game.index("enum Mode {"):game.index("struct Plot {")])
    harness = harness.replace("// PROP_COMMAND", game[game.index("case 8:case 9:{"):game.index("case 10:{")])
    functions = [text[text.index("static constexpr float tau="):text.index("static void dot(")],
                 text[text.index("static bool tapProp("):text.index('#include "festspan.h"')]]
    for name in ("dot", "line", "sprite", "festival", "cakeLights", "props"):
        start = text.index("static void " + name + "(")
        functions.append(text[start:text.index("\n}", start)+2])
    raw = zlib.decompress((ROOT / "art/box.z").read_bytes())
    if struct.unpack_from("<4sIII", raw) != (b"BOX1", len(raw), zlib.crc32(raw[12:]), 180):
        raise ValueError("图集格式或校验异常")
    images = bytearray()
    for i in (0, *range(38, 49), 50, 134, 140, 144, 145, 146):
        offset, w, h = struct.unpack_from("<IHH", raw, 16 + 8*i)
        images.extend(struct.pack("<HH", w, h))
        images.extend(raw[offset:offset + 2*w*h])
    temp = "E:/temp" if os.name == "nt" else None
    with tempfile.TemporaryDirectory(prefix="overlay-", dir=temp) as folder:
        work = Path(folder)
        (work / "overlay.cpp").write_bytes(harness.replace("// DRAW", "\n".join(functions)).encode("utf-8"))
        exe = "overlay.exe" if os.name == "nt" else "overlay"
        if Path(compiler).stem.lower() in ("cl", "clang-cl"):
            args = ["/nologo", "/std:c++14", "/utf-8", "/O2", "/EHsc", "/UNDEBUG", "/I"+str(SRC), "/Fe:"+exe]
        else:
            args = ["-std=c++14", "-O2", "-UNDEBUG", "-I", str(SRC), "-o", exe]
        env = dict(os.environ, TMP=folder, TEMP=folder, TMPDIR=folder)
        subprocess.run([compiler, *args, "overlay.cpp"], cwd=work, env=env, check=True)
        subprocess.run([str(work / exe)], input=images, cwd=work, env=env, check=True)


if __name__ == "__main__":
    main()
