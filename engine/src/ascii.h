#pragma once
// 经典鱼身、嘴形及波动节奏改编自魏征的 esp32-cyber-fish-tank。
// MIT 许可见 third_party/esp32-cyber-fish-tank-LICENSE.txt。
// 5×7 点阵、调色和其他生物独立绘制，不依赖外部字体。
namespace ascii {
struct Palette {uint16_t main,back,plant,light,accent;};
static const Palette palettes[]={
 {rgb(110,232,255),0x0000,rgb(78,220,130),rgb(120,190,255),rgb(255,190,66)},
 {0xff50,0x0840,0xfbc4,0xfd07,0xfffb},{0x9ff3,0x0020,0x4d09,0x4eea,0xeeea},
 {0x97ff,0x0025,0x2d5f,0xa53f,0xfeac},{0xfd79,0x1002,0xc237,0xdc1a,0xffda}
};
#ifdef CYBER_FISH_MODULE
static const Palette *pal; // 独立模块在当前帧选择调色板，避免绝对地址。
#else
static const Palette *pal=palettes;
#endif
// tail, spine, eye, number of segments. Zero uses each species' own body.
static int design=0;
static float whale=-1,shake=0,sleep=0;
static int sleepy=-1;
static bool cycle=false;
static double timeOfDay=-1;
static uint32_t glyph(char c){
#define G(a,b,c,d,e,f,g) ((a)<<24|(b)<<20|(c)<<16|(d)<<12|(e)<<8|(f)<<4|(g))
    switch(c){
    case '0':return G(6,9,9,9,9,9,6);case '1':return G(2,6,2,2,2,2,7);
    case '2':return G(6,9,1,2,4,8,15);case '3':return G(14,1,1,6,1,1,14);
    case '4':return G(2,6,10,10,15,2,2);case '5':return G(15,8,8,14,1,9,6);
    case '6':return G(6,8,8,14,9,9,6);case '7':return G(15,1,1,2,4,4,4);
    case '8':return G(6,9,9,6,9,9,6);case '9':return G(6,9,9,7,1,1,6);
    case '<':return G(1,2,4,8,4,2,1);case '>':return G(8,4,2,1,2,4,8);
    case '(':return G(2,4,8,8,8,4,2);case ')':return G(4,2,1,1,1,2,4);
    case '[':return G(7,4,4,4,4,4,7);case ']':return G(14,2,2,2,2,2,14);
    case '{':return G(3,4,4,8,4,4,3);case '}':return G(12,2,2,1,2,2,12);
    case 'o':return G(0,0,6,9,9,6,0);case 'O':return G(6,9,9,9,9,9,6);
    case '@':return G(6,9,11,11,8,7,0);case 'v':return G(0,0,9,9,9,6,0);
    case '^':return G(0,6,9,0,0,0,0);case 'x':return G(0,0,9,6,6,9,0);
    case '*':return G(0,9,6,15,6,9,0);case '+':return G(0,0,4,14,4,0,0);
    case '.':return G(0,0,0,0,0,6,6);case ':':return G(0,6,6,0,6,6,0);
    case '|':return G(4,4,4,4,4,4,4);case '!':return G(4,4,4,4,4,0,4);
    case '~':return G(0,0,0,5,10,0,0);case '-':return G(0,0,0,15,0,0,0);
    case '_':return G(0,0,0,0,0,0,15);case '=':return G(0,0,15,0,15,0,0);
    case '/':return G(1,1,2,2,4,4,8);case '\\':return G(8,8,4,4,2,2,1);
    case 'z':return G(0,0,15,2,4,15,0);case 'Z':return G(15,1,2,4,8,8,15);
    case 'w':return G(0,0,9,9,15,9,0);case 'u':return G(0,0,9,9,9,7,0);
    default:return 0;
    }
#undef G
}
inline char reverse(char c){
    switch(c){
    case '>':return '<';case '<':return '>';case '(':return ')';case ')':return '(';
    case '[':return ']';case ']':return '[';case '{':return '}';case '}':return '{';
    case '/':return '\\';case '\\':return '/';default:return c;
    }
}
inline void letter(float cx,float cy,char c,uint16_t ink,int alpha,int zoom=2){
    if(frameRows!=H&&(cy+zoom*4+2<frameTop||cy-zoom*4-2>=frameTop+frameRows))return;
    uint32_t g=glyph(c);
    int x=int(cx+.5f)-zoom*2,y=int(cy+.5f)-zoom*3;
    for(int j=0;j<7;j++){
        unsigned row=g>>(24-j*4);
        if(!(row&15))continue;
        for(int k=0;k<4;k++)if((row>>(3-k))&1){
            int px=x+k*zoom,py=y+j*zoom;
            if(zoom>1){
                blend(px-1,py,ink,alpha/6);blend(px+2,py,ink,alpha/6);
                blend(px,py-1,ink,alpha/6);blend(px,py+2,ink,alpha/6);
                blend(px+1,py,ink,alpha);blend(px,py+1,ink,alpha);blend(px+1,py+1,ink,alpha);
            }
            blend(px,py,ink,alpha);
        }
    }
}
inline void row(float x,float y,const char *s,uint16_t c,int a=250,int z=1){
    x-=float(strlen(s)-1)*2.5f*z;
    while(*s){letter(x,y,*s++,c,a,z);x+=z*5;}
}
// 两倍字号的笔画在整数坐标保持满亮。移动时只在边缘按覆盖面积分配亮度，
// 相邻实心格共用一条边，避免重复混色出现暗线。单像素字仍按原图绘制。
inline void movingLetter(float cx,float cy,char c,uint16_t ink,int alpha,int z){
    if(z==1){letter(cx,cy,c,ink,alpha,1);return;}
    uint32_t bits=glyph(c);
    if(!bits||alpha<1)return;
    int u=int(floorf(16*cx+.5f)),v=int(floorf(16*cy+.5f));
    int x=(u>>4)-4,y=(v>>4)-6,fx=u&15,fy=v&15;
    uint8_t prev[9]={};
    for(int j=0;j<=7;++j){
        unsigned row=j<7?(bits>>(24-4*j))&15:0;
        for(int i=0;i<9;i++){
            unsigned pair=row<<((i+1)>>1);
            // 奇数列在笔画中央，偶数列位于一对相邻格子的交界。
            int cur=(i&1)?int(pair&16):((pair&16)?fx:0)+((pair&8)?16-fx:0);
            int a=(prev[i]*fy+cur*(16-fy))*alpha>>8;
            if(a)blend(x+i,y+j*2,ink,a);
            if(cur)blend(x+i,y+j*2+1,ink,cur*alpha>>4);
            prev[i]=uint8_t(cur);
        }
    }
}
inline void tick(float dt){
    if(whale>=0){whale+=dt;if(whale>12)whale=-1;}
    if(shake>0)shake-=dt;
    if(sleep>0)sleep-=dt;

}
inline void seabed(int theme,float t){
    pal=&palettes[theme];
    if(frameTop<20||frameTop+frameRows>224)for(int i=0;i<24;i++){
        float x=5+i*10;
        letter(x,7+sinf(t*2+i*.6f)*(shake>0?3:1),'~',pal->light,150+i%3*30,2);
        letter(x,233-i%3,'.',pal->light,78,1);
    }
    for(int j=0;j<8;j++){
        int h=3+((j*23)%8);
        float x=8+j*31+(j%3)*4;
        for(int k=0;k<=h;k++){
            if(frameRows!=H&&(224-k*8<frameTop-5||224-k*8>=frameTop+frameRows+6))continue;
            float sway=sinf(t*1.6f-k*.51f+j)*(3+(shake>0?4:0));
            float px=x+sway*k*.36f,py=224-k*8;
            letter(px,py,k==h&&j%2?'*':sway>.8f?'\\':sway<-.8f?'/':'|',k==h&&j%2?pal->accent:pal->plant,115+k*11,1);
            if(k%3==1)letter(px+(k%2?-4:4),py-2,k%2?'\\':'/',pal->plant,158,1);
        }
    }
    for(int i=0;i<17;i++){
        float h=fmodf(t*(12+i%5)+i*79,218);
        letter(11+(i*37)%216+4*sinf(i+h*.05f),225-h,i%4?'.':'o',pal->light,105,1);
    }
    // A sand crab scavenges along the lower margin.
    float x=120+90*sinf(.29f*t);
    row(x,224,"/(@)\\",0xfbab);
    row(x,217,(int(t*2)%5)?"v   v":"*   *",0xfbab);
}
inline void drawWhale(float offset=0){
    if(whale<0)return;
    float x=282-27*whale,y=37+offset+7*sinf(whale*1.1f);
    row(x,y-7," ____  /",pal->light);
    row(x,y,"(o   )><",pal->main);
    row(x,y+7," \\___/  ",pal->light);
    if(whale>3&&whale<8)for(int i=-3;i<=3;i++){
        float u=fmodf(whale*1.1f+i*.12f,1.f);
        letter(x-6+u*i*5,y-10-u*55+u*u*40,i%2?'.':'o',pal->light,210,1);
    }
}
inline void fish(int k,int color,float x,float y,float len,float facing,float pitch,float phase,
                 int alpha,float bite,int hunger,bool asleep){
    const uint16_t colors[]={0xfd85,0xfaf2,0x565f,0x47f5,0xb49f,0xfb68,0xff69,0xf7ff,0x7bff,0x264b};
    uint16_t ink=k<5?pal->main:colors[color];
    if(k>=14 && k!=18){
        const float bob=sinf(phase);
        int sign=facing<0?-1:1;
        // Draw left-facing and right-facing glyphs separately for asymmetric fins.
        auto stripe=[&](float dy,const char* str,int zoom){
            float mid=(strlen(str)-1)*2.5f*zoom;
            for(int i=0;str[i];i++){
                float dx=5.f*i*zoom-mid;
                movingLetter(x+sign*dx,y+dy+pitch*dx,sign>0?str[i]:reverse(str[i]),ink,alpha,zoom);
            }
        };
        if(k==20){
            stripe(-10," Y Y ",2);stripe(0," \\|/ ",2);stripe(11,"_|||_",2);
        }else if(k==21){
            stripe(0,"><(=o>",2);
        }else if(k==22){
            stripe(-11," /\\  /\\ ",2);stripe(0,"|oo||oo|",2);stripe(12,"=U====U=",2);
        }else if(k==23){
            stripe(-10,"    ___  ",2);stripe(0,">((((((o>",2);stripe(9,bob>0?"  ~~~~~ ":"  _____ ",1);
        }else if(k==14){
            stripe(0,"~{o>",1);stripe(6,bob>0?" // ":" \\\\ ",1);
        }else if(k==15){
            stripe(-6+bob*4," /\\ ",1);stripe(0,"~<oo>",2);stripe(6-bob*4," \\/ ",1);
        }else if(k==16){
            stripe(-10,"   /\\  ",1);stripe(0,"><==o>",2);stripe(9,"   vvv",1);
        }else if(k==17){
            stripe(-9,"  ____ ",1);stripe(0,"}(__o>",2);stripe(9," \\___/ ",1);
        }else{
            stripe(-11,"{oo}",1);stripe(-3," /|\\",1);stripe(5,"  ( ",1);stripe(11,bob>0?"~<  ":"~>  ",1);
        }
        if(bite>=0)letter(x+sign*13,y-13,'*',pal->accent,200,1);
        return;
    }
    if(k>=5 && k!=18){
        const char* swimmers[]={"--{o>","/(@)\\","=(oo)>","(oo)","<=>","*","(oo)","=-[o>","(@)_"};
        float top=y+1.3f*sinf(phase);
        int zoom=len<31?1:2;
        row(x,top,swimmers[k-5],ink,alpha,zoom);
        if(k==6)row(x,top-10,sinf(phase)>0?"v   v":"*   *",ink);
        if(k==8||k==11)row(x,top+11,sinf(phase)>0?")()(":"()()",ink,210);
        if(k==7||k==12)row(x,top+10,sinf(phase)>0?" / / ":" \\ \\ ",ink);
        if(bite>=0)letter(x+11,top-9,'*',pal->accent,200,1);
        return;
    }
    // Fish run from tail to head. A left turn mirrors both the order and glyphs.
    char body[12]={};
    int n=0,dir=facing<0?-1:1;
    int count=hunger<25?4:hunger<70?3:2;
    char eye='o',rib='(';
    if(design){
        int p=design-1;const char* tails[]={"><","}>","~<","}<"};
        const char *tail=tails[p%4];body[n++]=tail[0];body[n++]=tail[1];
        rib="([=~"[p/4%4];eye="oO@*"[p/16%4];count=1+p/64%4;
        ink=colors[color];
    }else{
        body[n++]='>';body[n++]='<';
        if(k==1)rib='[';
        if(k==2){rib='-';count=2;}
        if(k==3)rib='{';
        if(k==4)eye='O';
        if(k==18){rib='|';count=3;ink=0xfc00;}
    }
    for(int j=0;j<count;j++)body[n++]=rib;
    body[n++]=asleep?'-':eye;body[n++]=bite>=0&&int(bite*7)%2?'<':'>';
    int z=len<38?1:2;
    float span=(n-1)*5.f*z;
    // 转身时先迎面再切到另一侧，让头、眼和尾之间有过渡。
    float side=fabsf(facing);
    int sideAlpha=alpha;
    if(side<.42f){
        float t=side/.42f;
        t=t*t*(3-2*t);
        sideAlpha=t>.75f?alpha:int(alpha*t*(4.f/3));
        int head=t<.25f?alpha:int(alpha*(1-t)*(4.f/3));
        float mx=x+facing*5*z;
        movingLetter(mx-7.5f*z,y,'(',ink,head,z);
        movingLetter(mx-2.5f*z,y,asleep?'-':eye,ink,head,z);
        movingLetter(mx+2.5f*z,y,asleep?'-':eye,ink,head,z);
        movingLetter(mx+7.5f*z,y,')',ink,head,z);
    }
    // 1.44 = 36/25，摆尾相位每 25 拍回绕时，字符刚好走完整周期。
    for(int i=0;i<n&&sideAlpha;i++){
        float back=1-i/float(n-1);
        float dx=(.41f-back)*span;
        float dy=sinf(phase*1.44f-i*.82f)*(.55f+2.2f*back);
        float cx=x+dir*dx*(.54f+.46f*fabsf(facing)),cy=y+dy+pitch*dx;
        movingLetter(cx,cy,dir==1?body[i]:reverse(body[i]),k==18&&!design&&i==3?0xffff:ink,sideAlpha,z);
    }
    if(asleep){row(x+9,y-14,"zz",0xffdf);letter(x+20,y-23,'Z',0xffff,212,1);}
    if(shake>0)letter(x,y-16,'!',pal->accent,232,1);
}
} // namespace ascii
