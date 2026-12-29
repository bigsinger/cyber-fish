// 验证小智 S3 的整行混色、边界裁剪和字形阴影，与原逐像素行为一致。
#define CYBERBOX_S3 1
#include "noteart.h"
#include <algorithm>
#include <cassert>
#include <cstdio>

using namespace noteart;
constexpr int guard=W*2;
static uint16_t actual[W*H+2*guard],expected[W*H+2*guard],colors[65536];

static void tint(){
    // 用所有 RGB565 底色检查卡片渐变的全部插值权重，覆盖舍入和分量进位。
    for(int w=14;w<=150;++w){
        uint16_t fill=mix565(rgb(4,19,42),rgb(17,52,74),w);
        for(unsigned i=0;i<65536;++i)colors[i]=i;
        detail::shade(colors,65536,fill);
        for(unsigned i=0;i<65536;++i)assert(colors[i]==mix565(i,fill,210));
    }
}

static void reset(){
    for(unsigned i=0;i<sizeof(actual)/sizeof(*actual);++i)
        actual[i]=expected[i]=uint16_t((i*1397u)^(i>>3));
}
static void compare(){
    assert(memcmp(actual,expected,sizeof actual)==0);
}

static void card(int x,int y,int w,int h){
    reset();
    constexpr uint16_t accent=rgb(255,193,121);
    canvas=actual+guard;
    detail::surface(x,y,w,h,accent);
    canvas=expected+guard;
    static constexpr int rim[]={8,5,4,3,2,1,1,1,0};
    for(int j=0;j<h+3;++j){
        int d=std::min(j,h-1-j),pad=rim[std::min(8,std::max(0,d))];
        int shadow=j<3?0:rim[std::min(8,std::min(j-3,h+2-j))];
        uint16_t edge=mix565(rgb(8,46,66),accent,j<h/2?136:76);
        uint16_t fill=mix565(rgb(4,19,42),rgb(17,52,74),150-136*j/h);
        for(int i=0;i<=w;++i){
            if(j<h&&i>=pad&&i<w-pad){
                bool border=d==0||i==pad||i==w-pad-1;
                detail::dot(x+i,y+j,border?edge:fill,border?(d?169:190):210);
            }else if(j>=3&&i>=(j<h?w-pad:shadow+1)&&i<=w-shadow)
                detail::dot(x+i,y+j,0,j==h+2?54:96);
        }
    }
    compare();
}

static void glyphs(){
    reset();
    Glyph g{};
    for(int width=1;width<=20;++width){
        g.width=width;
        for(int k=0;k<50;++k)g.bits[k]=uint8_t(width*89+k*53);
        for(int x:{1-width,11,W-width,W-1})for(int y:{10,20,29,76,191,210}){
            canvas=actual+guard;
            detail::inkGlyph(g,x,y);
            canvas=expected+guard;
            for(int j=0;j<20;++j)for(int i=0;i<width;++i){
                int p=20*j+i;
                if(y+j<detail::top||y+j>detail::bottom||!(g.bits[p>>3]&(128>>(p&7))))continue;
                detail::dot(x+i,y+j+1,rgb(0,9,23),195);
                detail::dot(x+i,y+j,rgb(255,249,226));
            }
            compare();
        }
    }
}

int main(){
    tint();
    for(int w:{100,167,228})for(int h=42;h<=174;h+=22)
        for(int x:{-w,-w+1,-19,(W-w)/2,W-9,W-1})for(int y:{30-h,29,52,207})
            card(x,y,w,h);
    glyphs();
    std::puts("PASS S3 note RGB565 tint, clipped card, glyphs and shadows");
}
