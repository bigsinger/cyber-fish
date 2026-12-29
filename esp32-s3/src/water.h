#pragma once
// 此头也可由提供自定义 blend 的独立绘图器引入。
#ifndef POND_FAST
#define POND_FAST
#endif
#include <stdint.h>
#include <math.h>

namespace water {
// Period 1024, amplitude 256. The two parabolas meet with equal slopes.
inline int wave(unsigned phase) {
    int a = int(phase & 511u) - 256;
    int q = 256 - (a*a >> 8);
    return (phase & 512u) ? -q : q;
}

// Bilinear highlights keep the smallest particles moving between pixels.
inline void POND_FAST glint(int x, int y, uint16_t color, int a) {
    int u = x & 15, v = y & 15;
    x >>= 4;
    y >>= 4;
    if(frameRows!=H && (y+1<frameTop||y>=frameTop+frameRows))return;
    blend(x,   y,   color, a*(16-u)*(16-v) >> 8);
    blend(x+1, y,   color, a*u*(16-v) >> 8);
    blend(x,   y+1, color, a*(16-u)*v >> 8);
    blend(x+1, y+1, color, a*u*v >> 8);
}

struct Shaft {
    uint8_t origin, radius, depth;
    int8_t slope;
};
inline void shafts(unsigned clock, int scene, uint16_t color) {
    // Each fan follows the direction of light in the source photograph.
    static const Shaft fan[3][4] = {
        {{90,5,92,-94},{102,9,138,-82},{114,5,108,-66},{130,7,122,-44}},
        {{76,6,95,-63},{108,9,133,-27},{126,5,112,-11},{148,8,126,24}},
        {{46,6,94,-21},{65,9,142,9},{78,5,114,36},{95,7,122,68}}
    };
    for (int i=0; i<4; ++i) {
        const Shaft &ray = fan[scene][i];
        unsigned phase = clock*(2+i)/11 + i*351;
        int peak = (scene==1 ? 26 : 19) + wave(phase*2)/32;
        int center = ray.origin*256 + wave(phase)*4;
        int slope = ray.slope + wave(phase+330)/36;
        int r = ray.radius;
        int inv = 256/(r*r);
        int start=frameTop>6?frameTop:6;
        int end=frameTop+frameRows<ray.depth?frameTop+frameRows:ray.depth;
        center+=slope*(start-6);
        for (int y=start; y<end; ++y) {
            center += slope;
            int power = (ray.depth-y)*peak;
            if (y<24) power = power*(y-6)/18;
            int a = power*inv;
            if (power<390) continue;
            int offset = (center & 255)>>4;
            for (int j=-r+1; j<=r; ++j) {
                int d = j*16-offset;
                int f = a*(r*r*256-d*d) >> 23;
                if (f>2) blend((center>>8)+j,y,color,f);
            }
        }
    }
}

// Trace small, broken arcs of focused light. The crests slide independently
// of their intensity to avoid a repeated row of flashing dots.
inline void ripples(unsigned clock, int scene, uint16_t color) {
    for (int i=0; i<51; ++i) {
        bool floorArc = i>=33;
        if (floorArc && scene==2) break;
        unsigned k = (i+11)*2654435761u;
        unsigned phase = (k>>12) + clock*(5+i%6)/8;
        int brightness = wave(phase);
        if (brightness < -110) continue;
        int x = int(k>>24);
        if (scene==0) x=52+((x*130)>>8);
        int y = floorArc ? 188+int((k>>8)%53) : int((k>>10)%23);
        int half = floorArc ? 9+i%8 : 3+i%6;
        int peak = floorArc ? (114+brightness)/12 : (114+brightness)/5;
        y = y*16 + wave(phase/2)/12;
        x += wave(phase/2+293)/38;
        if(frameRows!=H && ((y>>4)+5<frameTop || (y>>4)-5>=frameTop+frameRows))continue;
        int curve = wave(phase/2+709);
        for (int j=-half+1; j<half; ++j) {
            int weight = half*half-j*j;
            int h = y + ((curve*weight) >> (floorArc ? 11 : 12)) + j*(i%3-1);
            int a = peak*weight/(half*half);
            blend(x+j,h>>4,color,a*(16-(h&15))>>4);
            blend(x+j,(h>>4)+1,color,a*(h&15)>>4);
        }
    }
}

inline void light(float t, int scene) {
    unsigned clock = (unsigned)(t*256.f);
    const uint16_t c = scene==0 ? rgb(196,255,218) :
                       scene==1 ? rgb(169,255,255) : rgb(112,222,255);
    shafts(clock,scene,c);
    ripples(clock,scene,scene==2 ? rgb(170,241,255) : rgb(229,255,246));
    for (int i=0; i<22; ++i) {
        unsigned phase = i*137u + clock*(4+i%7)/19;
        int x = int((i*1739+clock*(i%5+2)/16)%4096) - 128 + wave(phase)/2;
        int y = int((i*2881+clock*(i%3+1)/9)%3824) + wave(phase+305)/5;
        int a = (i%4 ? 33 : 55) + wave(phase*2)/11;
        glint(x,y,c,a);
    }
}

// Coordinates and radii are in sixteenths of a pixel. Leave the water in
// the center clear and light just the curved interface of each air sphere.
inline void POND_FAST bead(int cx, int cy, int r, int alpha, uint16_t c) {
    if (r<14) {
        glint(cx,cy,c,alpha*3/5);
        return;
    }
    int reach = (r+30)>>4;
    if(frameRows!=H&&((cy>>4)+reach+1<frameTop||(cy>>4)-reach-1>=frameTop+frameRows))return;
    int mid = r*r;
    int inv = 4096/(r*2+8);
    for (int j=-reach; j<=reach; ++j) {
        if(frameRows!=H&&!inBand((cy>>4)+j))continue;
        int dy = j*16-(cy&15);
        for (int i=-reach; i<=reach; ++i) {
            int dx = i*16-(cx&15);
            int d = (dx*dx+dy*dy-mid)*inv;
            // A darker inner crescent makes the rim visible on bright leaves.
            if (r>32 && d < -45056 && d > -110592 && dy>0) {
                blend((cx>>4)+i,(cy>>4)+j,rgb(4,56,79),alpha/6);
                continue;
            }
            if (d < 0) d = -d;
            if (d > 65535) continue;
            int edge = 256-(d>>8);
            int spec = 82 - ((dx+dy)*14/r);
            int a = edge*alpha*spec >> 16;
            blend((cx>>4)+i,(cy>>4)+j,c,a);
        }
    }
    glint(cx-r*7/16,cy-r*10/16,0xffff,alpha);
    if (r>=32) {
        glint(cx-r*7/16+13,cy-r*10/16-4,0xffff,alpha*2/3);
        glint(cx+r/3,cy+r*3/4,c,alpha/2);
    }
}

inline void POND_FAST bubbles(float t, int scene) {
    static const uint8_t vents[3][4] = {{57,194,186,204},{68,181,202,179},{39,197,184,216}};
    static const uint8_t radius[] = {19,12,41,15,27,59,13,30,17,50,11,24};
    unsigned clock = (unsigned)(t*256.f);
    uint16_t color = scene==0 ? rgb(188,255,244) : rgb(167,238,255);
    for (int i=0; i<12; ++i) {
        int side = i<7 ? 0 : 2;
        int origin = vents[scene][side+1];
        int r = radius[i];
        int speed = 16 + r/3;
        int lift = int((clock*speed/16 + i*1321u) % ((origin+32)*16));
        int y = origin*16-lift;
        if (y < -80) continue;
        unsigned phase = clock*(i%4+8)/7 + i*429;
        int x = vents[scene][side]*16 + (i*83%157)-78 +
                wave(phase)/6 + wave(phase/3+180)/3;
        int alpha = 169 + r;
        if (lift<144) alpha = alpha*lift/144;
        if (y<288) alpha = alpha*(y+80)/368;
        bead(x,y,r+(lift>>10),alpha,color);
    }
}
}  // namespace water
