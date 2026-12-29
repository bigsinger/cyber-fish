#pragma once
#include <math.h>
#include <stdint.h>

// The reef is painted back to front once, into the static background.
namespace lagoon {
constexpr uint16_t ink(uint32_t v) {
    return rgb((v >> 16) & 255, (v >> 8) & 255, v & 255);
}

inline void row(int x, int y, int n, uint16_t c) {
    for (int i = 0; i < n; ++i) px(x + i, y, c);
}
inline void oval(int x, int y, int w, int h, uint16_t c) {
    for (int j = -h; j <= h; ++j) {
        int i = w;
        while (i > 0 && i*i*h*h + j*j*w*w > w*w*h*h) --i;
        row(x-i, y+j, 2*i+1, c);
    }
}
inline void beach() {
    const uint16_t sea[] = {ink(0x117598), ink(0x239cac), ink(0x4fc3c4),
        ink(0x8fdecf), ink(0xbfe3bc), ink(0xf8df9c), ink(0xffdf91)};
    const uint16_t glint[] = {ink(0x48c2cc), ink(0x7ae0db), ink(0xa1ebd6),
        ink(0xcef6da), ink(0xfff8c4), ink(0xfff6b6), ink(0xfff2b0)};
    for (int x = 0; x < 240; ++x) {
        const int tide = (int)(2*sinf(x*.109f)+2*cosf(x*.057f));
        for (int y = 186+tide; y < 240; ++y) {
            const int dist = (x-123)*(x-123);
            int d = y - 186 - tide - dist/200;
            int band = d < 3 ? 0 : d < 7 ? 1 : d < 12 ? 2 : d < 19 ? 3 :
                       d < 29 ? 4 : d < 42 ? 5 : 6;
            px(x,y,sea[band]);
        }
    }
    uint32_t seed = 75;
    for (int i = 0; i < 240; ++i) {
        seed = seed * 1664525u + 1013904223u;
        const int x = 44 + ((seed >> 16) % 148), y = 191 + ((seed >> 7) % 49);
        int band = (y - 187)/8;
        const int n = (i % 7 == 0) ? 6 + (seed & 15) : 1 + (seed & 3);
        for (int j = 0; j < n; ++j)
            px(x+j, y + ((j + x)%12 < 6), i%4 ? glint[band] : sea[band]);
    }
}

// Faceted, flat-topped basalt with cool shadows and a bright rim.
inline void rock(int x, int y, int w, int h, int offset) {
    const uint16_t face[] = {ink(0x101944), ink(0x172764), ink(0x234183),
        ink(0x2e6099), ink(0x288ea2), ink(0x54c7bd)};
    for (int j = 0; j <= h; ++j) {
        int step = j*16/h;
        int edge = step < 5 ? (5-step)*w/9 : step > 13 ? (step-13)*w/10 : 0;
        int a = -w+edge+(step/2+offset)%3;
        int b = w-edge-(step+offset)%3;
        for (int i = a; i <= b; ++i) {
            int k = (offset+step/3+i+2*w)/5;
            int side = x > 120 ? -i : i;
            int m = step + (k%4==0) - (k%3==0);
            int c = m < 2 ? 4 : m < 4 ? 3 : m < 8 ? 2 : m < 12 ? 1 : 0;
            if (m > 3 && side < -w/3 && c) c--;
            if (side > w*2/3 && m > 2 && m < 13) c++;
            if (step == 0 && k%3) c=5;
            px(x+i, y+j, face[c]);
        }
    }
}

// A blade has a kinked central vein and light on one side only.
inline void blade(int x, int y, int dx, int h, int w, int shade) {
    const uint16_t p[][4] = {
        {ink(0x083967), ink(0x075e80), ink(0x118da2), ink(0x31bcbb)},
        {ink(0x063d5d), ink(0x007b78), ink(0x14b784), ink(0x62e595)},
        {ink(0x075153), ink(0x179168), ink(0x74cf50), ink(0xdaf76a)}
    };
    for (int i=0; i<h; ++i) {
        float t = float(i)/h;
        int a = x + (int)(dx*t + (dx < 0 ? -1.f : 1.f)*w*.75f*sinf(t*6.28f));
        int r = 1 + (int)(w*(1.f-t)*t*4.f);
        row(a-r,y-i,r*2+1,p[shade][0]);
        row(a-r+1,y-i,r,p[shade][i<h/5 ? 0 : 1]);
        row(a+1,y-i,r,p[shade][i<h/4 ? 1 : 2]);
        if (i>h/3) px(a,y-i,p[shade][3]);
    }
}
inline void tuft(int x, int y, int h, int w, int s) {
    blade(x,y,-h/2,h*7/10,w,s);
    blade(x+3,y,h/3,h*9/10,w,s);
    blade(x-1,y,-h/9,h,w,s);
    blade(x-3,y,-h/3,h/2,w,s==0 ? 1 : 2);
    blade(x+1,y,h/2,h*5/9,w,s==0 ? 1 : 2);
}

inline void antler(int x, int y, int dir, int scale) {
    // Offsets measured upward from the base of the colony.
    static const int8_t branches[][5] = {
        {0,0, -2,14,4}, {-2,14, 4,21,3}, {4,21, 3,32,2},
        {3,32, -3,38,2}, {-3,38, -3,46,2}, {-3,41, -9,42,1},
        {-9,42, -10,47,1}, {3,30, 10,37,2}, {10,37, 10,43,2},
        {10,38, 16,39,1}, {16,39, 17,43,1},
        {-1,9, -13,17,3}, {-13,17, -13,31,2}, {-13,30, -8,34,1},
        {-13,29, -17,35,2}, {-17,35, -16,39,1}, {-13,20, -22,24,2},
        {-22,24, -23,29,1}, {-22,24, -27,26,1},
        {0,11, 11,14,3}, {11,14, 16,20,2}, {16,20, 16,29,2},
        {16,25, 11,28,1}, {16,23, 23,27,2}, {23,27, 24,33,1},
        {23,27, 28,28,1}, {28,28, 29,31,1}
    };
    for (int layer=0;layer<3;++layer) {
        for (const auto& v : branches) {
            int radius = (v[4]*scale+8)/16;
            if (radius<1) radius = 1;
            int r = layer==0 ? radius+1 : layer==1 ? radius : (radius-1)/2;
            for (int i=0;i<=16;++i) {
                int xx = x+dir*(v[0]*(16-i)+v[2]*i)*scale/256;
                int up = (v[1]*(16-i)+v[3]*i)*scale/256;
                uint16_t c = layer==0 ? ink(0x7f2457) :
                    layer==1 ? (up < scale ? ink(0xdb3764) : ink(0xff5b69)) :
                    (up < scale*2 ? ink(0xff9582) : ink(0xffca93));
                int rim = layer==2 ? radius/2 : 0;
                oval(xx-rim, y-up-rim, r, r, c);
            }
        }
    }
}

inline void sponge(int x,int y,int h,int w,int dx) {
    for (int i=0;i<h;++i) {
        int a = x + dx*i/h;
        int r = w - (i<h/2);
        row(a-r-1,y-i,r*2+3,ink(0x38235f));
        row(a-r,y-i,r*2+1,ink(0x683aab));
        row(a-r,y-i,r+2,ink(0xad62dd));
        row(a-r+1,y-i,2,ink(0xeb95f5));
        if (i%7==2) px(a+1,y-i,ink(0x7537b6));
        if (i%9==4) px(a-1,y-i,ink(0xffbeec));
    }
    oval(x+dx,y-h,w+1,4,ink(0xf292ed));
    oval(x+dx,y-h-1,w,3,ink(0xffcdfb));
    oval(x+dx,y-h-1,w-1,2,ink(0x452275));
    row(x+dx-2,y-h,4,ink(0x9141b6));
}

inline void shell(int x,int y,int r) {
    oval(x+1,y+1,r+1,1,ink(0xc99c7b));
    oval(x,y,r,1,ink(0xf59780));
    row(x-r+1,y-1,r+1,ink(0xfff3ca));
    px(x-1,y,ink(0xffdfac));
}

inline void star(int x,int y) {
    static const char* const pixels[] = {
        "          oo",
        "         o..o",
        "         o.+o",
        "        o.+++o",
        "        o.+*+o",
        "       o.+++++o",
        " oooooo.+++++++oooooo",
        "o.....++++*+++++....+o",
        " o++*+++++++++++++*+o",
        "  oo+++xx++++xx+++oo",
        "    o++xx++++xx++o",
        "     o++++++*+++o",
        "     o++*++++*++o",
        "    o+++++oo+++++o",
        "    o+++oo  oo+++o",
        "   o++oo      oo++o",
        "   ooo          ooo"
    };
    oval(x+10,y+15,12,2,ink(0xdda268));
    for (int j=0; j<17; ++j)
        for (int i=0; pixels[j][i]; ++i) {
            char c = pixels[j][i];
            if (c!=' ') px(x+i,y+j,c=='o'?ink(0xc44b42) : c=='.'?ink(0xffcb60) :
                c=='+'?ink(0xff773a) : c=='*'?ink(0xffe376) : ink(0x522346));
        }
}
}  // namespace lagoon

inline void drawReef() {
    using namespace lagoon;
    beach();
    tuft(9,204,60,4,0);
    tuft(54,205,38,3,0);
    tuft(227,209,65,5,0);
    tuft(198,203,46,4,0);
    rock(15,190,43,60,1);
    rock(219,188,42,60,3);
    antler(28,206,1,16);
    antler(180,202,-1,12);
    rock(50,200,21,30,4);
    rock(185,196,24,32,2);
    tuft(4,225,45,4,1);
    tuft(58,219,27,3,1);
    tuft(231,218,47,4,1);
    sponge(28,220,26,5,-7);
    sponge(37,222,33,6,2);
    sponge(34,224,19,5,-1);
    sponge(210,214,44,6,4);
    sponge(201,216,35,6,-2);
    sponge(196,218,24,5,-8);
    tuft(219,212,24,2,1);
    rock(27,218,54,34,3);
    rock(222,210,44,37,2);
    rock(66,225,22,20,0);
    rock(164,223,28,24,4);
    tuft(18,246,37,4,1);
    tuft(48,241,20,2,2);
    tuft(161,232,29,3,1);
    tuft(203,243,39,3,1);
    antler(231,247,1,12);
    rock(0,235,33,22,3);
    rock(198,233,41,23,3);
    rock(74,236,27,18,1);
    shell(79,218,3);
    shell(87,220,2);
    shell(137,215,2);
    shell(132,232,3);
    star(100,215);
}
