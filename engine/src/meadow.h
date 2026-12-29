#pragma once
#include <math.h>
#include <stdint.h>

// 在每一帧复制星露溪谷底图后、绘制鱼群之前调用。
namespace meadow {
namespace detail {

inline void mill(float t) {
    // 网页静图自带风车叶片。恢复被叶片遮住的像素后再绘制当前角度。
    // 高 16 位是 RGB565，低 16 位是画面内的像素序号。
    static_assert(W == 240 && H == 240, "Meadow requires a 240 x 240 canvas");
    static constexpr uint32_t under[] FISH_ROM = {
        // meadow.py begin
        0xfe710660u, 0xf472074fu, 0xf4720750u, 0xf4720751u, 0xf4720752u, 0xf4b2083fu, 0xf4920840u,
        0xf4920841u, 0xf4920842u, 0xf4920843u, 0xf4920844u, 0xf4d2092eu, 0xf4d2092fu, 0xf4d20930u,
        0xf4d20931u, 0xf4b20932u, 0xf4b20933u, 0xfd310a0eu, 0xf4f10a1eu, 0xf4f10a1fu, 0xf4f10a20u,
        0xf4f10a21u, 0xf4f10a22u, 0xfe710afeu, 0xfe710affu, 0xfd310b0du, 0xfd110b0eu, 0xfd110b0fu,
        0xfd110b10u, 0xfd110b11u, 0xe3d30b12u, 0xfd910bedu, 0xfd910beeu, 0xfd910befu, 0xfd910bf0u,
        0xfd710bf1u, 0x49280bfdu, 0xfd500bfeu, 0xfd300bffu, 0xfd300c00u, 0xe3d30c01u, 0xfdb00cddu,
        0xfdb00cdeu, 0xfdb00cdfu, 0xfdb00ce0u, 0xfd900ce1u, 0xfd900ce2u, 0xb1a70cecu, 0xb1a70cedu,
        0x49280ceeu, 0xfd700cefu, 0xfd700cf0u, 0xfdd00dccu, 0xfdd00dcdu, 0xfdd00dceu, 0xfdd00dcfu,
        0xfdd00dd0u, 0xfdb00dd1u, 0xfdb00dd2u, 0xfdb00dd3u, 0xb1a70ddcu, 0xb1a70dddu, 0x49280ddeu,
        0xfd310ddfu, 0xfdf00ebdu, 0xfdf00ebeu, 0xfdf00ebfu, 0xfdd00ec0u, 0xfdd00ec1u, 0xfdd00ec2u,
        0xfdd00ec3u, 0xfdd00ec4u, 0x49280ec5u, 0xb1a70ecbu, 0xb1a70eccu, 0xb1a70ecdu, 0xb1a70eceu,
        0x49280ecfu, 0xfe100fafu, 0xfe100fb0u, 0xfe100fb1u, 0xfe100fb2u, 0xfdf00fb3u, 0x49280fb4u,
        0xfc0a0fb5u, 0xfc0a0fb6u, 0xb1a70fbbu, 0xb1a70fbcu, 0xb1a70fbdu, 0xb1a70fbeu, 0xfe3010a1u,
        0xfe3010a2u, 0x492810a3u, 0xfc0a10a4u, 0xfc0a10a5u, 0xfc0a10a6u, 0xfc0a10a7u, 0xb1a710aau,
        0xb1a710adu, 0xfc0a1193u, 0xfc0a1194u, 0xfc0a1195u, 0xfc0a1196u, 0xb1a71199u, 0xb1a7119au,
        0xb1a7119bu, 0x49281285u, 0x49281286u, 0x49281288u, 0x49281289u, 0x4928128au, 0x4928128bu,
        0x4928128cu, 0xfe301377u, 0xfe301378u, 0xfe301379u, 0xfe30137au, 0xfe30137bu, 0xfe30137cu,
        0xbb2a137du, 0xfe301468u, 0xfe301469u, 0xfe30146au, 0xfe30146bu, 0xfe30146cu, 0xbb2a146eu,
        0x4149146fu, 0xfe301559u, 0xfe30155au, 0xfe30155bu, 0xbb2a155eu, 0xbb2a155fu, 0x41491560u,
        0xecd11561u, 0xfe301647u, 0xfe30164au, 0xbb2a164du, 0xbb2a164eu, 0xbb2a164fu, 0x41491650u,
        0xecd11651u, 0xecd11652u, 0xecd11653u, 0xfe301736u, 0xfe301737u, 0xfe301738u, 0xfe301739u,
        0xbb2a173eu, 0xbb2a173fu, 0x41491740u, 0xecd11741u, 0xecd11742u, 0xecd11743u, 0xecd11744u,
        0xecd11745u, 0xfe301825u, 0xfe301826u, 0xfe301827u, 0xfe301828u, 0xfe301829u, 0xbb2a182fu,
        0x41491830u, 0x41491831u, 0xecd11832u, 0xecd11833u, 0xecd11834u, 0xecd11835u, 0x93311836u,
        0x230a1837u, 0xfe301915u, 0xfe301916u, 0xfe301917u, 0x71a81918u, 0x41491921u, 0xecd11922u,
        0xecd11923u, 0x93311924u, 0x93311925u, 0x230a1926u, 0x230a1927u, 0x64891928u, 0xfe301a04u,
        0xfe301a05u, 0xfe301a06u, 0xfe301a07u, 0x71a81a08u, 0x93311a12u, 0x93311a13u, 0x95691a14u,
        0x93311a15u, 0x93311a16u, 0x93311a17u, 0x41491af3u, 0xfe301af4u, 0xfe301af5u, 0xfe301af6u,
        0xfe301af7u, 0x95691b03u, 0x338b1b04u, 0x93311b05u, 0x62ce1b06u, 0x93311b07u, 0x338b1be2u,
        0x41491be3u, 0xfe301be4u, 0xfe301be5u, 0xfe301be6u, 0xfe301be7u, 0x93311bf5u, 0x62ce1bf6u,
        0xeceb1cd2u, 0xeceb1cd3u, 0xeceb1cd4u, 0xeceb1cd5u, 0xeceb1cd6u, 0x230a1ce6u, 0x95691dc1u,
        0x82081dc2u, 0xfe301dc3u, 0xfe301dc4u, 0x82081dc5u, 0xfe301dc6u, 0x51681eb0u, 0x51681eb1u,
        0x82081eb2u, 0x51681eb3u, 0x51681eb4u, 0x82081eb5u, 0x51681fa2u, 0x51681fa3u, 0x51681fa4u,
        0x51681fa5u, 0xfe302094u,
        // meadow.py end
    };
    for (auto &entry : under) {
        uint32_t p=fishrom::aligned32(&entry);
        unsigned i=(p & 65535)-frameTop*W;
        if(i<unsigned(W*frameRows))canvas[i]=uint16_t(p>>16);
    }

    const float a = t * .32f + .56549f;
    const int c = int(cosf(a) * 256), s = int(sinf(a) * 256);
    const uint16_t ink = rgb(80, 39, 59);
    for (int y = -15; y <= 15; ++y) {
        if(frameRows!=H&&!inBand(20+y))continue;
        for (int x = -15; x <= 15; ++x) {
            int d = x*x + y*y;
            if (d > 235) continue;
            uint16_t color = ink;
            int alpha = 255;
            if (d <= 5) {
                if (d <= 1) color = rgb(255, 199, 93);
            } else {
                // 旋转坐标系，折到第一支叶片。内框是木条，外框是帆布。
                int radius = x*c + y*s, lateral = y*c - x*s;
                if (lateral*lateral > radius*radius) {
                    int prev = radius;
                    radius = lateral;
                    lateral = -prev;
                }
                if (radius < 0) {
                    radius = -radius;
                    lateral = -lateral;
                }
                if (radius > 3920) continue;
                int width = radius < 990 ? 164 : 395 + radius / 23;
                int edge = width - (lateral < 0 ? -lateral : lateral);
                if (edge <= -112) continue;
                alpha = edge > 143 ? 255 : edge + 112;
                if (radius > 1200 && radius < 3650 && edge > 220) {
                    color = ((radius - 1180) % 765 > 508)
                        ? rgb(202, 118, 66) : rgb(255, 242, 184);
                }
            }
            blend(186 + x, 20 + y, color, alpha);
        }
    }
}

inline void smoke(float t) {
    for (int j = 0; j < 5; ++j) {
        float u = t * .20f + .20f * j;
        u -= floorf(u);
        int x = 62 - int(8*u + sinf(7*u + .5f*t) * 1.5f);
        int y = 16 - int(16*u);
        int a = int(158*(1-u));
        int w = (u > .26f) + (u > .50f);
        for (int dx = -w; dx <= w; ++dx) {
            blend(x+dx, y, rgb(255, 235, 205), a);
            blend(x+dx+1, y-1, rgb(255, 217, 189), a*2/3);
        }
    }
}

inline void spark(int x, int y, int a) {
    if (a <= 0) return;
    const uint16_t shine = rgb(255, 251, 204);
    blend(x, y, shine, a);
    for (int i = -2; i <= 2; ++i) {
        if (!i) continue;
        int k = (i == 1 || i == -1) ? a*2/3 : a/4;
        blend(x+i, y, shine, k);
        blend(x, y+i, shine, k);
    }
}

}  // namespace detail

inline void animate(float seconds) {
    if(frameTop<=35)detail::mill(seconds);
    if(frameTop<=16)detail::smoke(seconds);

    // 河面反光随波纹断续漂移，宝石偶尔闪一下。
    if(frameTop<=65 && frameTop+frameRows>49)for (int i = 0; i < 24; ++i) {
        float u = seconds * (1.1f + .17f*(i%6)) + i*12.73f;
        int a = int(180 * sinf(u));
        if (a <= 0) continue;
        int x = 33 + i*37 % 174 + int(4*sinf(u*.5f));
        int y = 52 + i*11 % 12;
        for (int j = 0; j < 3+i%6; ++j)
            blend(x+j, y, rgb(255, 248, 185), a);
        if (x > 93 && x < 156) detail::spark(x+2, y, a*2-80);
    }
    if(frameTop+frameRows<=209||frameTop>228)return;
    constexpr int jewels[][2] = {{60,212}, {188,212}, {125,226}};
    for (int i = 0; i < 3; ++i) {
        float t = seconds * (.84f + i*.07f) + i*3.41f;
        detail::spark(jewels[i][0], jewels[i][1], int(2000*(sinf(t)-.87f)));
    }
}

}  // namespace meadow
