#pragma once
#include "pixels.h"

// 动画运行时仅借用字形数组。卡片不保留 UTF-8 文本，也不申请堆内存。
namespace noteart {
struct Glyph { uint8_t width; uint8_t bits[50]; };
struct Line { uint8_t first,limit,width; }; // [first,limit)，宽度单位为像素
struct Page {
    const Glyph *glyphs;
    Line lines[7];
    uint8_t rows,width,height,category,direction;
    uint32_t durationMs;
};
// 展示和预览始终只使用当前页的七行。后续页只存字形区间，不保留临时字符串。
// 每个非空行至少消耗一个码点，每个空行至少消耗一个换行标记，总行数不会超过 64。
struct Card : Page {
    struct Span { uint8_t first,limit; };
    Span pending[64-7];
    uint8_t queued,next;
};
constexpr uint32_t slideMs=600;

namespace detail {
constexpr int top=29,bottom=210,column=204;
enum Flag { Text=0, Latin=1, Space=2, Opening=4, Closing=8, Break=16 };

inline unsigned codepoint(const char *&s) {
    unsigned p=uint8_t(*s++);
    if(p<128)return p;
    int n=p<224?1:p<240?2:3;
    p&=63u>>n;
    while(n--)p=(p<<6)|(uint8_t(*s++)&63u);
    return p;
}

inline uint8_t flags(unsigned p) {
    if(p=='\n'||p=='\r')return Space|Break;
    if(p==' '||p=='\t'||p==0xa0||p==0x3000)return Space;
    if((p>='A'&&p<='Z')||(p>='a'&&p<='z')||(p>='0'&&p<='9')||
       (p>=0xc0&&p<=0x24f)||p=='\'')return Latin;
    switch(p){
        case '(':case '[':case '{':case '<':case U'（':case U'【':case U'《':
        case U'“':case U'‘':case U'「':case U'『':case U'〈':return Opening;
        case ')':case ']':case '}':case '>':case '.':case ',':case '!':case '?':
        case ';':case ':':case '%':case U'）':case U'】':case U'》':case U'”':case U'’':
        case U'」':case U'』':case U'〉':case U'…':case U'，':case U'。':case U'！':
        case U'、':case U'？':case U'；':case U'：':case U'～':return Closing;
    }
    return Text;
}

// 按剩余行数计算每个断点的代价。优先不断词、避开行首句末标点，再平衡各行。
// 最坏情况下每行也能放 10 个全宽字，7 行必能容纳 64 字。
inline void layout(Page &c,const char *s,int count) {
    uint8_t attr[64],cut[7][64];
    int cost[65];
    constexpr int inf=100000000;
    c.durationMs=2*slideMs+2400;
    for(int i=0;i<count;++i){
        unsigned u=codepoint(s);
        attr[i]=flags(u);
        if(u==0x2019&&i&&(attr[i-1]&Latin))attr[i]=Latin;
        cost[i]=inf;
        c.durationMs+=u<0x3000?65:175;
    }
    cost[count]=0;
    // 从左到右更新，下标更大的后缀仍保留上一轮的代价。
    for(int rows=0;rows<7;++rows)for(int i=0;i<count;++i){
        int best=inf,width=0,penalty=0;
        for(int j=i;j<count;++j){
            width+=c.glyphs[j].width;
            if(width>column)break;
            int gap=column-width;
            int score=cost[j+1]+penalty+8000+gap*gap/8;
            if(j+1<count){
                if((attr[j]&Latin)&&(attr[j+1]&Latin))score+=64000;
                if((attr[j]&Opening)||(attr[j+1]&Closing))score+=24000;
                if(attr[j+1]&Space)score+=2000;
                if(attr[j]&Closing)score-=650; // 优先在语义停顿处换行
            }
            if(score<best){best=score;cut[rows][i]=uint8_t(j+1);}
            if(attr[j]&Break)penalty+=80000;
        }
        cost[i]=best;
    }
    c.width=100;
    for(int i=0;i<count;){
        int end=cut[6-c.rows][i],width=0;
        for(int j=i;j<end;++j)width+=c.glyphs[j].width;
        c.lines[c.rows++]={uint8_t(i),uint8_t(end),uint8_t(width)};
        if(width+24>c.width)c.width=uint8_t(width+24);
        i=end;
    }
    c.height=uint8_t(42+22*(c.rows-1));
}

inline void dot(int x,int y,uint16_t ink,int a=255) {
    if(y>=top&&y<=bottom)blend(x,y,ink,a);
}

#if defined(CYBERBOX_S3) && !defined(__wasm__)
// 内部底色每行相同，透明度固定为 210。预先取出蓝色整数部分，
// 剩下的蓝色和舍入偏置至多 31*46+255，装得进红色以下的 11 位。
// 这样能直接用原 RGB565 的红蓝两段同时乘 46，舍入与 mix565 相同。
inline void shade(uint16_t *dst,int n,uint16_t fill) {
    const uint32_t blue=(fill&31u)*210+128;
    const uint32_t rb=(fill&0xf800u)*210+(128u<<11)+(blue&255);
    const uint32_t green=(fill&0x07e0u)*210+(128u<<5);
    for(int i=0;i<n;++i){
        const uint32_t c=dst[i];
        const uint32_t a=((c&0xf81fu)*46+rb)>>8;
        const uint32_t b=((c&0x07e0u)*46+green)>>8;
        dst[i]=((a&0xf807u)|(b&0x07e0u))+(blue>>8);
    }
}
#endif

inline void surface(int x,int y,int w,int h,uint16_t accent) {
    static constexpr uint8_t rim[]={8,5,4,3,2,1,1,1,0};
    int first=y<top?top-y:0,last=y+h+2>bottom?bottom-y:h+2;
    if(frameRows!=H){
        if(y+first<frameTop)first=frameTop-y;
        if(y+last>=frameTop+frameRows)last=frameTop+frameRows-1-y;
    }
    for(int j=first;j<=last;++j){
        int d=j<h/2?j:h-1-j;
        int pad=rim[d<0?0:d>8?8:d];
        int l=x+pad,r=x+w-pad;
        // 只画卡片轮廓以外的阴影，不重复压暗透明背景。
        if(j>=3){
            int offset=j-3<h/2?j-3:h+2-j;
            int edge=rim[offset>8?8:offset];
            int from=j<h?r:x+edge+1;
            for(int i=from;i<x+w-edge+1;++i)blend(i,y+j,0,j==h+2?54:96);
        }
        if(j>=h)continue;
        int a=d==0?105:84;
        uint16_t edge=mix565(rgb(8,46,66),accent,j<h/2?136:76);
        uint16_t fill=mix565(rgb(4,19,42),rgb(17,52,74),150-136*j/h);
        if(l<0)l=0;
        if(r>W)r=W;
#if defined(CYBERBOX_S3) && !defined(__wasm__)
        if(l>=r)continue;
        auto *row=canvas+(y+j-frameTop)*W;
        if(d==0){
            for(int i=l;i<r;++i)row[i]=mix565(row[i],edge,a+85);
            continue;
        }
        if(l==x+pad){row[l]=mix565(row[l],edge,a+85);++l;}
        if(r==x+w-pad&&r>l){--r;row[r]=mix565(row[r],edge,a+85);}
        shade(row+l,r-l,fill);
#else
        for(int i=l;i<r;++i){
            bool border=d==0||i==x+pad||i==x+w-pad-1;
            blend(i,y+j,border?edge:fill,border?a+85:210);
        }
#endif
    }
}

inline void ornament(int x,int y,int category,uint16_t accent,uint32_t ms) {
    alignas(4) static const uint16_t icons[6][11] FISH_ROM={
        {0x000,0x1fc,0x3fe,0x603,0x707,0x78f,0x7df,0x6fb,0x7ff,0x3fe,0x000}, // 信笺
        {0x000,0x38e,0x7df,0x7ff,0x7ff,0x7ff,0x3fe,0x1fc,0x0f8,0x070,0x020}, // 爱心
        {0x020,0x020,0x070,0x070,0x7ff,0x3fe,0x1fc,0x1fc,0x1dc,0x38e,0x202}, // 星星
        {0x000,0x38e,0x7df,0x7df,0x7df,0x7df,0x7df,0x7df,0x050,0x7df,0x070}, // 书本
        {0x090,0x120,0x090,0x000,0x7fe,0x7f9,0x7f9,0x7fe,0x3f0,0x000,0x7fe}, // 热茶
        {0x070,0x1e2,0x3c7,0x382,0x780,0x780,0x7c1,0x3e3,0x3fe,0x1fc,0x070}, // 月亮
    };
    for(int j=0;j<11;++j){
        if(!inBand(y+j-5))continue;
        unsigned mask=fishrom::aligned16(icons[category]+j);
        uint16_t ink=j<3?mix565(accent,0xffff,75):accent;
        for(int i=0;i<11;++i)
            if(mask&(0x400>>i))dot(x+i-5,y+j-5,ink);
    }
    // 短光带和呼吸星点，不改变正文的亮度。
    for(int side=-1;side<=1;side+=2){
        int t=(ms/6+(side>0?45:0))%256;
        int pulse=110+(t>127?255-t:t);
        for(int k=11;k<27;++k)dot(x+k*side,y,accent,22+(27-k)*7);
        int a=x+33*side;
        dot(a,y,0xffff,pulse);
        dot(a+1,y,accent,pulse);dot(a-1,y,accent,pulse);
        dot(a,y+1,accent,pulse);dot(a,y-1,accent,pulse);
        dot(a+7*side,y-2,accent,290-pulse);
    }
}

#if defined(CYBERBOX_S3) && !defined(__wasm__)
// 只走有墨迹的位。Xtensa 的 NSAU 可直接给出最高有效位到左边缘的距离。
inline unsigned columnOf(uint32_t bits){
#ifdef __GNUC__
    return __builtin_clz(bits);
#else
    unsigned col=0;while(!(bits&(0x80000000u>>col)))++col;
    return col;
#endif
}
inline void inkGlyph(const Glyph &g,int x,int y){
    const int left=x<0?-x:0,right=x+g.width>W?W-x:g.width;
    if(right<=left||right>20)return;
    const uint32_t visible=(~0u>>left)&(~0u<<(32-right));
    uint32_t previous=0;
    for(int j=0;j<=20&&y+j<=bottom;++j){
        if(y+j<top)continue;
        uint32_t ink=0;
        if(j<20){
            const auto *p=g.bits+20*j/8;
            // 一个 20 位字形行恰好跨三字节，末行读取 [47,49]。
            ink=((uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8));
            ink=(ink<<((j&1)*4))&visible;
        }
        // 下一行的实心笔画会覆盖前一行的阴影，跳过这部分混色和回写。
        uint32_t shadeBits=previous&~ink;
        previous=ink;
        if(!inBand(y+j))continue;
        auto *row=canvas+(y+j-frameTop)*W;
        while(shadeBits){
            const unsigned i=columnOf(shadeBits);
            auto &d=row[x+int(i)];
            d=mix565(d,rgb(0,9,23),195);
            shadeBits^=0x80000000u>>i;
        }
        while(ink){
            const unsigned i=columnOf(ink);
            row[x+int(i)]=rgb(255,249,226);
            ink^=0x80000000u>>i;
        }
    }
}
#endif
inline void textLine(const Card &c,const Line &line,int x,int y) {
    if(y>bottom||y+20<top)return;
    if(frameRows!=H&&(y>=frameTop+frameRows||y+20<frameTop))return;
    for(int k=line.first;k<line.limit;++k){
        const Glyph &g=c.glyphs[k];
        if(x<W&&x+g.width>0){
#if defined(CYBERBOX_S3) && !defined(__wasm__)
            inkGlyph(g,x,y);
#else
            for(int j=0;j<20;++j){
                if(y+j<top||y+j>bottom)continue;
                if(frameRows!=H&&(y+j>=frameTop+frameRows||y+j+1<frameTop))continue;
                for(int i=0;i<g.width;++i){
                    int p=20*j+i;
                    if(!(g.bits[p>>3]&(128>>(p&7))))continue;
                    dot(x+i,y+j+1,rgb(0,9,23),195);
                    dot(x+i,y+j,rgb(255,249,226));
                }
            }
#endif
        }
        x+=g.width;
    }
}
} // namespace detail

inline void prepare(Card &c,const char *utf8,const Glyph *glyphs,int count,int category,int direction) {
    c={};
    if(!utf8||!glyphs||count<1||count>64)return;
    c.glyphs=glyphs;
    c.category=uint8_t(unsigned(category)<6?category:0);
    c.direction=uint8_t(unsigned(direction)<4?direction:0);
    // 不改变存储协议。按 Unicode 码点同步推进点阵下标，转义符对应的两枚字形不显示。
    bool forced=false;
    for(const char *p=utf8;*p;++p)if(*p=='\\'&&p[1]=='n'){forced=true;break;}
    if(!forced){detail::layout(c,utf8,count);return;}

    c.width=100;
    c.durationMs=2*slideMs+2400;
    auto line=[&](int first,int last,int width){
        if(c.rows<7){
            c.lines[c.rows++]={uint8_t(first),uint8_t(last),uint8_t(width)};
            if(width+24>c.width)c.width=uint8_t(width+24);
            c.durationMs+=175*(last-first);
        }else if(c.queued<sizeof(c.pending)/sizeof(c.pending[0])){
            c.pending[c.queued++]={uint8_t(first),uint8_t(last)};
        }
    };
    int begin=0,blank=0;
    const char *start=utf8,*p=utf8;
    for(int i=0;i<=count;){
        if(i<count&&!(i+1<count&&p[0]=='\\'&&p[1]=='n')){
            detail::codepoint(p);++i;continue;
        }
        if(i>begin){
            // 每段内部继续按原有的英文断词、中文标点和像素宽度自动排版。
            while(blank>0){line(begin,begin,0);--blank;}
            Page part={};part.glyphs=glyphs+begin;
            detail::layout(part,start,i-begin);
            for(unsigned r=0;r<part.rows;++r){
                const auto &row=part.lines[r];
                line(begin+row.first,begin+row.limit,row.width);
            }
        }else if(c.rows){++blank;}
        if(i==count)break;
        i+=2;p+=2;begin=i;start=p;
    }
    if(!c.rows){c.durationMs=0;return;}
    c.height=uint8_t(42+22*(c.rows-1));
}

// 跨页时保留同一条目的分类、方向和播放位置。跳过分页交界处的空白，避免显示全空卡片。
inline bool nextPage(Card &c){
    while(c.next<c.queued&&c.pending[c.next].first==c.pending[c.next].limit)++c.next;
    if(c.next==c.queued)return false;
    c.rows=0;c.width=100;c.durationMs=2*slideMs+2400;
    while(c.next<c.queued&&c.rows<7){
        auto part=c.pending[c.next++];
        int width=0;
        for(unsigned i=part.first;i<part.limit;++i)width+=c.glyphs[i].width;
        c.lines[c.rows++]={part.first,part.limit,uint8_t(width)};
        if(width+24>c.width)c.width=uint8_t(width+24);
        c.durationMs+=175*(part.limit-part.first);
    }
    c.height=uint8_t(42+22*(c.rows-1));
    return true;
}

// 方向 0～3 分别向右、向左、向下、向上。卡片整体移动，字形始终正向。
inline bool draw(const Card &c,uint32_t elapsedMs) {
    if(elapsedMs>=c.durationMs)return false;
    static constexpr uint16_t colors[]={
        rgb(255,193,121),rgb(255,115,150),rgb(255,218,81),
        rgb(114,219,255),rgb(115,240,191),rgb(195,168,255)
    };
    int x=(W-c.width)/2,y=(H-c.height)/2;
    uint32_t left=c.durationMs-elapsedMs;
    if(elapsedMs<slideMs||left<slideMs){
        bool entering=elapsedMs<slideMs;
        float u=1.f-float(entering?elapsedMs:left)/slideMs;
        int distance=c.direction<2?x+c.width+3:y+c.height-detail::top+4;
        int shift=int(distance*u*u*(3.f-2.f*u)+.5f);
        if(entering!=bool(c.direction&1))shift=-shift;
        if(c.direction<2)x+=shift;
        else y+=shift;
    }
    if(x>=W||x+c.width+1<=0||y>detail::bottom||y+c.height+2<detail::top)return true;
    if(frameRows!=H&&(y>=frameTop+frameRows||y+c.height+2<frameTop))return true;
    uint16_t accent=colors[c.category];
    detail::surface(x,y,c.width,c.height,accent);
    detail::ornament(x+c.width/2,y+9,c.category,accent,elapsedMs);
    for(int k=0;k<c.rows;++k){
        const Line &line=c.lines[k];
        detail::textLine(c,line,x+(c.width-line.width)/2,y+17+22*k);
    }
    return true;
}
} // namespace noteart
