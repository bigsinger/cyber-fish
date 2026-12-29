#pragma once
#include <math.h>
#include <stdint.h>
#if defined(CONFIG_IDF_TARGET_ESP32S3)
#include "packedart.h"
#else
#include "fishdata.h"
#endif

// Unit-length coordinates have the gill/torso pivot 60% from the tail.
// The caller supplies a clipped blend(x,y,rgb565,alpha8) function.
namespace aquatic {
inline float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
inline float smooth(float x) { x=clamp01(x); return x*x*(3.f-2.f*x); }

struct Bend {
    int x, gain, offset;
};

// A travelling wave starts just aft of the gills and builds toward the
// tail, whose projected span and fan height change during the stroke.
// Compute the inverse warp once per texture column, not per destination pixel.
inline void buildSpine(Bend *out, int w, int h, float phase, int kind) {
    const float amp = kind == 1 ? .053f : kind == 0 ? .089f : .079f;
    const float step = 4.9f / w, incC = cosf(step), incS = sinf(step);
    float s = sinf(phase), c = cosf(phase);
    const float iw = 1.f/w;
    for (int i=0; i<w; ++i) {
        float d = clamp01(1.f - 1.56f * i * iw);
        float gain = d*d;
        int x = i-int(gain*(.097f*w)*s*s + .5f);
        float stretch = 1.f+gain*.14f*c;
        float shift = gain * (amp*w) * s;
        out[i].x = x;
        out[i].gain = int(4096.f*stretch);
        out[i].offset = int(16777216.f*(h*.5f-shift*stretch));
        float ns = s*incC+c*incS;
        c = c*incC-s*incS;
        s = ns;
    }
}

// Rotate and scale about the sprite centre. Stepping the inverse map in
// fixed point leaves just integer arithmetic inside each scanline.
template<bool flex>
inline void draw(const Sprite &image, float cx, float cy, float width, float height,
                 float dir, float cs, float sn, int opacity, const Bend *spine) {
    if (opacity < 1 || width < 1.f || height < 1.f) return;
    const int w=image.w, h=image.h;
    const float margin=flex ? width*.105f : 0.f;
    const float hx=.5f*width*fabsf(cs)+(.5f*height+margin)*fabsf(sn);
    const float hy=.5f*width*fabsf(sn)+(.5f*height+margin)*fabsf(cs);
    const int x0=int(cx-hx)-1, x1=int(cx+hx)+1;
    const int y0=int(cy-hy)-1, y1=int(cy+hy)+1;
    const float du=4096.f*w/width, dv=4096.f*h/height;
    const int ux=int(du*cs*dir), uy=int(du*sn);
    const int vx=int(-dv*sn*dir), vy=int(dv*cs);
    int u0=int((x0-cx)*ux+(y0-cy)*uy) + w*2048;
    int v0=int((x0-cx)*vx+(y0-cy)*vy) + (flex ? 0 : h*2048);
    for (int y=y0; y<=y1; ++y, u0+=uy, v0+=vy) {
        int u=u0, v=v0;
        for (int x=x0; x<=x1; ++x,u+=ux,v+=vx) {
            int sx=u>>12, sy;
            if ((unsigned)sx >= (unsigned)w) continue;
            if (flex) {
                const Bend &z=spine[sx];
                sx=z.x;
                if (sx<0) continue;
                // Test the unwarped coordinate before multiplying so the
                // Q24 result also fits on the taller angelfish sprite.
                if (v < -390000 || v > 390000) continue;
                sy=((v>>2)*z.gain+(z.offset>>2))>>22;
            } else {
                sy=v>>12;
            }
            if ((unsigned)sy >= (unsigned)h) continue;
            const uint32_t pixel=image.pixels[sy*w+sx];
            if (pixel) blend(x,y,uint16_t(pixel),int((pixel>>16)*(opacity+1))>>8);
        }
    }
}

inline void sideView(int kind, float x, float y, float l, float yaw, float pitch,
                     float phase, float dir, int a) {
    const Sprite &skin=body[kind];
    const float cs=cosf(pitch), sn=sinf(pitch);
    float w=l*yaw;
    Bend spine[128];
    buildSpine(spine,skin.w,skin.h,phase,kind);
    draw<true>(skin,x-.1f*dir*w*cs,y-.1f*w*sn,w,l*skin.h/skin.w,dir,cs,sn,a,spine);

    // The near pectoral fin rotates about its own root and paddles at
    // a different cadence from the tail. It folds toward the head in a turn.
    if (!wing[kind].w) return;
    float beat=phase*.72f+kind*1.3f;
    float extent=.84f+.16f*cosf(beat);
    float angle=pitch+.29f*sinf(beat);
    float cf=cosf(angle), sf=sinf(angle);
    float pivotX=.15f*w, pivotY=.04f*l;
    float dx=-.13f*w*extent, dy=.065f*l;
    float fx=x+dir*(cs*pivotX-sn*pivotY+cf*dx-sf*dy);
    float fy=y+sn*pivotX+cs*pivotY+sf*dx+cf*dy;
    draw<false>(wing[kind],fx,fy,.32f*w*extent,.23f*l,dir,cf,sf,a,nullptr);
}
} // namespace aquatic

// Species: 0 goldfish, 1 freshwater angelfish, 2 neon tetra, 3 koi, 4 blue tang.
// Positive pitch points the snout down regardless of swim direction.
inline void paintFish(int kind, float cx, float cy, float length, float facing,
                      float pitch, float phase, int alpha) {
    if ((unsigned)kind >= 5u || alpha<=0 || length<2.f) return;
    float f=aquatic::clamp01(fabsf(facing));
    float width=sqrtf(.0784f+.9216f*f*f);
    if (f>.035f) {
        int a=int(alpha*aquatic::smooth((f-.035f)*5.8f));
        aquatic::sideView(kind,cx,cy,length,width,pitch,phase,facing<0?-1.f:1.f,a);
    }
    if (f<.37f) {
        const aquatic::Sprite &face=aquatic::head[kind];
        int a=int(alpha*aquatic::smooth((.37f-f)*4.65f));
        float w=.5f*length*(1.f+.10f*sinf(phase));
        aquatic::draw<false>(face,cx+.2f*facing*length,cy+.08f*pitch*length,
                             w,length*face.h/128.f,1.f,1.f,0.f,a,nullptr);
    }
}
