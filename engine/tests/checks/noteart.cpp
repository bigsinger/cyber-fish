// 使用不对称的合成字形，独立检查 20×20 位图的顺序、布局和滚动边界。
#include "noteart.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>

using namespace noteart;
static_assert(sizeof(Glyph)==51,"glyph format");
constexpr int guard=W*3;
constexpr uint16_t untouched=0xf81f;
static uint16_t screen[guard+W*H+guard];
static Glyph glyphs[64];

static bool ink(int k,int i,int j) {
    return (i==0&&j==0)||(i==glyphs[k].width-1&&j==19)||
           i==(j+k)%glyphs[k].width||((k+2*i+5*j)%11==3);
}

static void letter(int k,int width) {
    auto &g=glyphs[k];
    g={};
    g.width=uint8_t(width);
    for(int y=0;y<20;y++)for(int x=0;x<width;x++)if(ink(k,x,y)) {
        int b=y*20+x;
        g.bits[b/8]|=uint8_t(0x80>>(b%8));
    }
}

struct Bounds {
    int left=W,right=-1,top=H,bottom=-1;
};

static Bounds frame(const Card &c,uint32_t ms) {
    std::fill(screen,screen+W*H+2*guard,untouched);
    bool playing=draw(c,ms);
    assert(playing==(ms<c.durationMs));
    Bounds area;
    for(int i=-guard;i<W*H+guard;++i)if(canvas[i]!=untouched) {
        assert(playing && i>=29*W && i<211*W);
        area.left=std::min(area.left,i%W);
        area.right=std::max(area.right,i%W);
        area.top=std::min(area.top,i/W);
        area.bottom=std::max(area.bottom,i/W);
    }
    return area;
}

static void readable(const Card &c,int count) {
    assert(c.rows>=1 && c.rows<=7 && c.width<=228 && c.height<=182);
    Bounds area=frame(c,c.durationMs/2);
    assert(area.left>0 && area.right<W-1 && area.top<=120 && area.bottom>=120);
    int k=0;
    for(int r=0;r<c.rows;++r) {
        const auto &line=c.lines[r];
        assert(line.first==k && line.limit>k && line.limit<=count && line.width<=204);
        int left=(W-c.width)/2+(c.width-line.width)/2;
        int y=(H-c.height)/2+17+22*r, x=left;
        for(;k<line.limit;++k) {
            for(int i=0;i<glyphs[k].width;++i)for(int j=0;j<20;++j) {
                bool drawn=canvas[(y+j)*W+x+i]==rgb(255,249,226);
                assert(drawn==ink(k,i,j));
            }
            x+=glyphs[k].width;
        }
        assert(x-left==line.width);
    }
    assert(k==count);
}

static void layoutCases() {
    Card c{};
    std::string s;
    for(int n=1;n<=64;++n) {
        s+=n%3==0?"🌙":n%3==1?"鱼":"A";
        letter(n-1,1+(n*17)%20);
        prepare(c,s.c_str(),glyphs,n,n%6,n%4);
        readable(c,n);
    }
    const std::string words="Take a little time to enjoy the moon tonight.";
    for(int i=0;i<int(words.size());++i) {
        if(words[i]==' ')glyphs[i]={6,{}};
        else letter(i,11);
    }
    prepare(c,words.c_str(),glyphs,int(words.size()),3,0);
    assert(c.rows>1);
    for(int i=1;i<c.rows;++i)assert(words[c.lines[i].first-1]==' ');
    for(int i=0;i<64;++i)letter(i,20);
    // 第 11 字是逗号，第 10 字是开引号，均须避开相应的行首或行末。
    prepare(c,"一二三四五六七八九十，十一",glyphs,13,0,0);
    assert(c.rows==2 && c.lines[1].first!=10);
    prepare(c,"一二三四五六七八九“十”",glyphs,12,1,1);
    assert(c.rows==2 && c.lines[0].limit!=10);
    prepare(c,"甲",glyphs,1,0,0);
    assert(c.durationMs==3775 && c.rows==1);
    readable(c,1);
}

static void movement() {
    for(int d=0;d<4;++d) {
        Card c{};
        {
            std::string longText;
            for(int i=0;i<64;++i)longText+="鱼";
            prepare(c,longText.c_str(),glyphs,64,d,d);
        } // 原字符串已经销毁，动画只应使用字形和排版结果。
        assert(c.rows==7 && c.durationMs==14800);
        assert(frame(c,0).right<0);
        const auto start=frame(c,slideMs/2);
        const auto hold=frame(c,slideMs);
        const auto later=frame(c,c.durationMs-slideMs);
        const auto end=frame(c,c.durationMs-slideMs/2);
        assert(hold.left==later.left && hold.right==later.right &&
               hold.top==later.top && hold.bottom==later.bottom);
        auto center=[d](Bounds b) {
            assert(b.right>=0);
            int v=d<2?b.left+b.right:b.top+b.bottom;
            return d%2?-v:v;
        };
        assert(center(start)<center(hold) && center(hold)<center(end));
        readable(c,64);
        for(uint32_t ms=1;ms<slideMs;ms+=17) {
            frame(c,ms);
            frame(c,c.durationMs-ms);
        }
        assert(frame(c,c.durationMs).right<0);
        assert(frame(c,UINT32_MAX).right<0);
    }
}


// 字符串与原始点阵一一对应。两枚转义字符均不得画到屏上，也不能吃掉后一个字形。
static void lineBreaks(){
    for(int k=0;k<64;k++)letter(k,20);
    for(unsigned d=0;d<4;d++){
        Card c{};
        prepare(c,"鱼🌙\\nHi\\n\\n早安",glyphs,12,0,d);
        assert(c.rows==4&&c.width==100&&c.height==108&&!c.queued);
        assert(c.lines[0].first==0&&c.lines[0].limit==2);
        assert(c.lines[1].first==4&&c.lines[1].limit==6);
        assert(!c.lines[2].width&&c.lines[2].first==c.lines[2].limit);
        assert(c.lines[3].first==10&&c.lines[3].limit==12);
        frame(c,slideMs);
        for(unsigned r=0;r<c.rows;r++){
            int y=(H-c.height)/2+17+22*r;
            const auto &line=c.lines[r];
            for(int j=0;j<20;j++)for(int x=0;x<40;x++){
                bool drawn=canvas[(y+j)*W+100+x]==rgb(255,249,226);
                assert(drawn==(r!=2&&ink(line.first+x/20,x%20,j)));
            }
        }
        assert(!nextPage(c));
        prepare(c,"\\n\\n甲\\n",glyphs,7,0,d);
        assert(c.rows==1&&c.lines[0].first==4&&c.lines[0].limit==5);
        prepare(c,"\\n\\n",glyphs,4,0,d);
        assert(!c.rows&&!draw(c,0)&&!nextPage(c));
        prepare(c,"A\\tB",glyphs,4,0,d);assert(c.rows==1&&c.lines[0].limit==4);
        prepare(c,"一二三四五六七八九十甲\\n末",glyphs,14,0,d);
        assert(c.rows==3&&c.lines[1].limit==11&&c.lines[2].first==13);
        std::string many="A";
        for(int i=1;i<22;++i)many+="\\nA";
        prepare(c,many.c_str(),glyphs,64,0,d);
        int pages=0,seen=0;
        do {
            assert(c.direction==d&&c.rows>=1&&c.rows<=7);
            assert(frame(c,slideMs).left>0);
            for(unsigned i=0;i<c.rows;++i){
                assert(c.lines[i].first==3*seen&&c.lines[i].limit==3*seen+1);
                assert(c.lines[i].width==20);++seen;
            }
            ++pages;
        }while(nextPage(c));
        assert(pages==4&&seen==22);
    }
}

int main() {
    canvas=screen+guard;
    layoutCases();
    movement();lineBreaks();
    puts("OK 1-64 glyphs, 204px lines, 4 directions, rows 29..210, 3775..14800 ms for Chinese");
}
