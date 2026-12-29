#pragma once
#include <stdint.h>
#include <math.h>

// Hand-painted electronic fish. A..G shade each hull, H..L the trim,
// I marks the eye lens, and P is a travelling light inside the circuit.
// 1..4 are two levels of transparent light spill, in two different hues.
namespace neonfish {
struct Tile { int w, h; const char *cells; };
static constexpr uint16_t palette[][16] = {
    {0xffb2,0xfda5,0xfb83,0xf9e4,0xc0ca,0x60ec,0x1066,0x7fff,0xffff,0x177f,0x23db,0x11f4,0x5a70,0xa390,0xffb7,0x07ff},
    {0xfe5f,0xfb7f,0xc9bf,0x819d,0x4916,0x290e,0x0865,0x8fff,0xffff,0x07ff,0x245f,0x11d2,0x5230,0xbd5d,0xff49,0x175f},
    {0xefff,0x3fff,0x261f,0x0bdc,0x1a14,0x090d,0x0065,0xfdbe,0xffff,0xfa0f,0xf0ae,0x906b,0x5230,0xbd5d,0xff4e,0xf7ff},
    {0xefff,0x4ff8,0x06f7,0x0574,0x0ad3,0x116b,0x0886,0xffb5,0xffff,0xfc0c,0xf9aa,0xc069,0x5c74,0xbffe,0xff2d,0xfed0},
    {0xcfdf,0x077f,0x057f,0x1b1f,0x2178,0x2870,0x0845,0xfff6,0xffff,0xff66,0xfd21,0xca43,0x5230,0xbd5d,0xffff,0xffc5}
};

static constexpr Tile pulse = {30,19,
    "...........11111.............."
    "..........1222221............."
    "..1111...12ABBBA211..........."
    ".122221.12BCCCABA22111........"
    "12ABBA212BDDEEBBCBA2221......."
    ".12BCBA22BEFFFGFFFFBAA211....."
    "..12BCA2FEAABBBCCACBBBA221...."
    "..12BDABEFBCCCBAGCCCABBBA21..."
    "...12BFHJGFCDECCGACABGGGCA21.."
    "...12CBJJFGGPPPPGACCGIHGGBA21."
    "..12ABJGJFPPGEEDGACDGGGGBCCA21"
    ".12ABDEJGFFFDPDKGAECFBCCBGB21."
    "12ABCCB4BEECDEFFGFCEDFGDCA21.."
    "12ABB2212BFEDEEBLGFFFFCBA21..."
    ".122211.12BBBAEFEECBBAA221...."
    "..111....122DDEEBBA222211....."
    "..........12ABBA2221111......."
    "...........12222111..........."
    "............1111.............."
};

static constexpr Tile veil = {27,27,
    "........11................."
    ".......12211..............."
    "......12AA2211............."
    "......12ABBA221............"
    ".......12BCDAA21..........."
    "........2CECCBA21.........."
    ".......12BFDGDBA211........"
    "......12BEFHKFEBA221......."
    "..11.12BFEAJBAABBBA21......"
    ".12212BBAJGFBBFABABA21....."
    "12AA22CGPFGECDFJAGABB21...."
    "12BCABGGPFECCDGJBGGAAB21..."
    ".12BCBAEFPPPCDFJBGGGGBA21.."
    ".12BAJGFCGBPPDGJGIHGGBBA21."
    ".12BCBCEGGDFBEFJGGGGCDBAA21"
    "12BAAFGJPPGFDEGJBFDDBGAB21."
    "12AA21DGFFGGDFGJBFFECB221.."
    ".122112BFBGGPFGJBEBAA211..."
    "..11..12CEJPFDFGABA221....."
    ".......12CDGGDBA2A211......"
    ".......12BEFDA22B21........"
    "......12BDEBA214J43........"
    ".....12ABBBA224J43........."
    "....12ABA2222AJ43.........."
    "...12AA22112A243..........."
    "....12211..1213............"
    ".....11.....1.............."
};

static constexpr Tile blink = {19,11,
    "........11........."
    "..1...1122111......"
    ".121.122AB22211...."
    "12A222AABBAAB2211.."
    ".12BCBDFCCFGGBA221."
    ".12BPPPPPPGGIGGBA21"
    ".12CCKKKJJBAAGBA21."
    "12A224KKJECBB2221.."
    ".121.342BE222111..."
    "..1....121.11......"
    "........1.........."
};

static constexpr Tile frost = {32,17,
    "..............1111.............."
    "...........11122221............."
    "..11......1222AAAA2111.........."
    ".12211...12ABBBCBBA2221111......"
    "12AB221.122BFBCCFDBAAB222211...."
    ".12BCB212AGEFBFFGFBJKJABAA221..."
    ".12ACDB2BBCDAJJJAABKKJABBJBA21.."
    "..12BDBAFBGGAJKJABBGGGFAGGGBA21."
    "..12BGJJBPPPGJJGFFGBCAGGIHGBBA21"
    "..12BJBJFCBGPPPDBDFBBCGGGGGBCA21"
    ".12BCDBAAGFGGJFEEFBFGBAGDCCBB21."
    ".12BCCB22BBEJKJDBGFBCCABBAA221.."
    "12ABB221122BBJJGDCCCBAAA22211..."
    ".122211..12BCBBAABBBA222111....."
    "..111....12AA2222BB22111........"
    "..........12211112211..........."
    "...........11....11............."
};

static constexpr Tile arc = {28,20,
    "...........11111............"
    ".........112222211.........."
    "........122BBBBB2211........"
    ".......12BBCACCBAA221......."
    "..111.12CDDEEGDCCCBA21......"
    ".122212CEGFBBBAACBCBA21....."
    "12AAB21DGGCBAAAAAGABBA21...."
    ".12JKAFGFCDEFBBCBGGAABA21..."
    ".34JJKAGFEBCCDCGFBCGGGAB21.."
    "..34JJAAGPPPFECBGCCGIHGBA21."
    "..34JJKAGGFFPPPPGFBGGGGBAA21"
    ".34JKAFGBCDJGGGGEFBCEFECBA21"
    ".14JJG1FECCCCDFBBCFEEDBA221."
    "12AAB211FEDDDBAEECDDDBA211.."
    ".12221.12BCDEFFFFGFFBA21...."
    "..111...12BCEEDDCBBAA21....."
    ".........12BBCCCBA2221......"
    "..........12ABBA22111......."
    "...........1222211.........."
    "............1111............"
};

static constexpr Tile wingA = {10,9,
    ".....111.."
    "....12221."
    "...12AAA21"
    "..12ACHG1."
    ".12BCEG3.."
    "12BEFG3..."
    "12ABG1...."
    ".1221....."
    "..11......"
};

static constexpr Tile wingB = {9,8,
    "....111.."
    "...12221."
    "..32AAB21"
    ".34HCG21."
    "34JDG11.."
    "12AB21..."
    ".1221...."
    "..11....."
};

static constexpr Tile front = {16,15,
    ".......11......."
    "......1221......"
    ".....12AB21....."
    "....12ABBA21...."
    "...12ABCDBA21..."
    "..12BFFEEFFB21.."
    "...1GIGCCGIG1..."
    "..12GGGBBGGG21.."
    ".12BAJBGGBJAB21."
    "12ABGCDEEDCGBA21"
    "12BG2BFPGFB2GB21"
    "12A212BCDB212A21"
    ".121.12AB21.121."
    "..1...1221...1.."
    ".......11......."
};

static constexpr Tile species[] = {pulse,veil,blink,frost,arc};

struct Shift { int column, scale, offset; };

inline float soften(float v) {
    return v<=0.f ? 0.f : v>=1.f ? 1.f : v*v*(3.f-2.f*v);
}
inline void stroke(Shift *columns, const Tile &tile, float phase) {
    // A lateral stroke shortens the tail and bends the hinge behind it.
    float s=sinf(phase), c=cosf(phase), span=float(tile.w-4);
    for(int x=0;x<tile.w;++x){
        float hinge=1.f-(x-2.f)*(1.84f/span);
        hinge=hinge>1.f?1.f:hinge<0.f?0.f:hinge;
        float bend=hinge*hinge;
        float dy=span*.094f*bend*(s*hinge+c*(1.f-hinge)*1.8f);
        int fold=int(.093f*span*bend*s*s+.5f);
        columns[x]={x-fold, int((1.f+.15f*c*bend)*1024.f),
                     int((tile.h*.5f-dy)*4194304.f)};
    }
}

// Nearest-cell sampling keeps the illuminated traces square. Projecting
// back into the tile avoids holes when the fish pitches or reverses.
template<bool articulated>
inline void draw(const Tile &t, const uint16_t *ink, float x, float y,
                 float sx, float sy, float dir, float c, float s, int a,
                 const Shift *cols, int led, int power) {
    if(a<1) return;
    float halfW=sx*t.w*.5f, halfH=sy*(t.h*.5f+(articulated?2.f:0.f));
    float hx=fabsf(c)*halfW+fabsf(s)*halfH;
    float hy=fabsf(s)*halfW+fabsf(c)*halfH;
    int x0=int(x-hx)-1,x1=int(x+hx)+1,y0=int(y-hy)-1,y1=int(y+hy)+1;
    int ux=int(4096.f*c*dir/sx),uy=int(4096.f*s/sx);
    int vx=int(-4096.f*s*dir/sy),vy=int(4096.f*c/sy);
    int u0=t.w*2048+int((x0-x)*ux+(y0-y)*uy);
    int v0=(articulated?0:t.h*2048)+int((x0-x)*vx+(y0-y)*vy);
    for(int j=y0;j<=y1;j++,u0+=uy,v0+=vy){
        int u=u0,v=v0;
        for(int i=x0;i<=x1;++i,u+=ux,v+=vx){
            int ix=u>>12,iy;
            if((unsigned)ix>=(unsigned)t.w)continue;
            if(articulated) {
                const Shift &z=cols[ix];
                ix=z.column;
                if(ix<0)continue;
                iy=(v*z.scale+z.offset)>>22;
            }else iy=v>>12;
            if((unsigned)iy>=(unsigned)t.h)continue;
            char p=t.cells[iy*t.w+ix];
            if(p=='.')continue;
            if(p<'A'){
                int spill=(p=='2'||p=='4')?power:power/3;
                blend(i,j,ink[p>'2'?9:1],(a*spill)>>8);
                continue;
            }
            if(p=='P'){
                int delta=ix-led;
                if(delta==0)p='I';
                else if(delta==1 || delta==-1)p='H';
                else if(delta>1)p='K';
            }
            blend(i,j,ink[p-'A'],a);
        }
    }
}
} // namespace neonfish

// Identical motion inputs and gill pivot to the natural fish renderer.
inline void paintCyberFish(int kind, float cx, float cy, float length,
                           float facing, float pitch, float phase, int alpha) {
    if((unsigned)kind>=5u || length<3.f || alpha<=0)return;
    using namespace neonfish;
    const Tile &t=species[kind];
    const uint16_t *ink=palette[kind];
    float f=fabsf(facing), dir=facing<0?-1.f:1.f;
    float yaw=sqrtf(.0784f+.9216f*f*f);
    float cycle=phase*(.48f/6.2831853f);
    cycle-=floorf(cycle);
    int lamp=int(63+15*sinf(phase*.72f+kind));
    int led=int((.16f+cycle*.52f)*t.w);
    if(f>.035f){
        float c=cosf(pitch),s=sinf(pitch),w=length*yaw;
        float unit=length/(t.w-4);
        int a=int(alpha*soften((f-.035f)*5.8f));
        Shift columns[32];
        stroke(columns,t,phase);
        draw<true>(t,ink,cx-dir*w*.1f*c,cy-w*.1f*s,unit*yaw,unit,dir,c,s,
                   a,columns,led,lamp);
        if(kind!=2){
            // The side stabilizer paddles on a separate servo cycle.
            const Tile &fin=kind==1||kind==3?wingB:wingA;
            float beat=.72f*phase+kind*1.8f;
            float sf=sinf(pitch+.36f*sinf(beat)), cf=cosf(pitch+.36f*sinf(beat));
            float fx=unit*yaw*(.78f+.19f*cosf(beat));
            float dx=-.5f*fx*(fin.w-5), dy=.5f*unit*(fin.h-5);
            float ax=cx+dir*(.126f*w*c-.032f*length*s+dx*cf-dy*sf);
            float ay=cy+.126f*w*s+.032f*length*c+dx*sf+dy*cf;
            draw<false>(fin,ink,ax,ay,fx,unit,dir,cf,sf,a,nullptr,led,26);
        }
    }
    if(f<.37f){
        int a=int(alpha*soften((.37f-f)*4.65f));
        float k=length*.036f;
        float height=kind==1?1.60f:kind==2?.81f:1.f;
        draw<false>(front,ink,cx+.2f*facing*length,cy+.08f*pitch*length,
                    k*(1.f+.09f*sinf(phase)),k*height,1.f,1.f,0.f,a,nullptr,6,lamp);
    }
}
