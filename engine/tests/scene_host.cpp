// 由 scene_host.py 在临时目录编译。以内存替代 Flash，解压交给 Python zlib。
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "scene_host:%d %s\n", \
                                                 __LINE__, #expr); std::abort(); } } while (0)
#define CYBER_SCENE_LUA
#define CYBER_SCENE_SPANS
using Inflate = int (*)(const uint8_t*, unsigned, uint8_t*, unsigned);
static Inflate inflateHost;
static unsigned esp_random() { return unsigned(std::rand()); }

static unsigned crc32(unsigned c, const void *data, unsigned size) {
    const uint8_t *p = static_cast<const uint8_t*>(data);
    c = ~c;
    for (unsigned i=0; i<size; ++i) {
        c ^= p[i];
        for (unsigned k=0; k<8; ++k) c = (c>>1) ^ ((c&1) ? 0xedb88320u : 0);
    }
    return ~c;
}

static bool validImage(const uint8_t *data, unsigned size, unsigned length) {
    std::vector<uint8_t> pixels(length);
    return inflateHost(data, size, pixels.data(), length) != 0;
}

#include "bundleformat.h"

namespace sceneStorage {
static uint8_t *decode(const uint8_t *data, unsigned size, unsigned length, bool zlib) {
    auto *result = static_cast<uint8_t*>(std::malloc(length));
    CHECK(zlib && result && inflateHost(data, size, result, length));
    return result;
}
}

namespace packages {
struct Profile { uint8_t fields[13]; };
static struct Settings { Profile row[1]; } config, *settings = &config;
static struct Storage {
    Meta items[1];
    const uint8_t *data;
    unsigned size;
    uint8_t *load(unsigned slot, File file) const {
        CHECK(!slot && file.pos <= size && file.bytes <= size - file.pos);
        auto *buf = static_cast<uint8_t*>(std::malloc(file.bytes));
        CHECK(buf);
        return static_cast<uint8_t*>(std::memcpy(buf, data+file.pos, file.bytes));
    }
} storage, *db = &storage;
static bool has(unsigned slot) { return slot == 0; }
static const Meta *meta() { return db->items; }
}

#include "scenebridge.h"

using scene3::player;
using Frame = std::vector<uint16_t>;
constexpr unsigned pixels = 240 * 240;

static Frame draw(unsigned bg=0, unsigned style=0, unsigned op=255, unsigned mask=255,
                  unsigned elapsed=1150) {
    const auto &m = *packages::meta();
    const auto file = m.image[bg];
    // 实际背景参与合成。前后各留一行，检测边缘裁切写越界。
    Frame guarded(pixels+480, 0xa57a);
    uint16_t *screen = guarded.data()+240;
    CHECK(inflateHost(packages::db->data+file.pos, file.bytes,
                      reinterpret_cast<uint8_t*>(screen), pixels*2));
    auto *saved=scene3::spans.data;
    if(!std::strcmp(m.id,"studio.hearth"))CHECK(saved);
    if(saved){
        Frame reference=guarded;
        scene3::spans.data=nullptr;
        player.sprites(reference.data()+240,mask,bg,style,op,elapsed,op<8 ? m.duration[op]:0);
        scene3::spans.data=saved;
        player.sprites(screen,mask,bg,style,op,elapsed,op<8 ? m.duration[op]:0);
        CHECK(reference==guarded);
    }else player.sprites(screen, mask, bg, style, op, elapsed, op<8 ? m.duration[op] : 0);
    for (int i=0; i<240; ++i) CHECK(guarded[i]==0xa57a && screen[pixels+i]==0xa57a);
    return Frame(screen, screen+pixels);
}

static void signalTest() {
    const auto &m = *packages::meta();
    CHECK(!std::strcmp(m.id, "sample.signal") && !m.scene.script.bytes);
    CHECK(!std::strcmp(reinterpret_cast<char*>(player.program+120), "点亮"));
    auto &v = player.vars;
    auto off = draw();
    CHECK(std::count(off.begin(), off.end(), 0x0088) == pixels);
    player.emit(m.scene.click, 120, 120);
    auto on = draw();
    CHECK(on[120*240+120] == 0xffe0 && std::count(on.begin(), on.end(), 0xffe0)==32*32);
    CHECK(draw(0,0,255,0)==off);
    player.emit(1,0,0);
    CHECK(draw()==off);
    for (unsigned i=0; i<256; ++i) player.emit(2,0,0);
    CHECK(v[1]==255);
    player.emit(3,0,0);
    CHECK(v[1]==254);
    player.emit(4,0,0);
    CHECK(v[1]==0);
    player.emit(5,0,0);
    CHECK(v[1]>=0 && v[1]<=99);
    player.emit(6,0,0);
    player.advance(1000);
    player.emit(7,0,0);
    player.advance(1000);
    CHECK(v[2]==1);
}

static void tick(int seconds) {
    while (seconds-- > 0) player.advance(1000);
    CHECK(!player.fault);
}

static void gardenTest(uint16_t *shots) {
    const auto &m = *packages::meta();
    auto &v = player.vars;
    CHECK(!std::strcmp(m.id, "studio.garden") && m.scene.script.bytes);
    CHECK(m.scene.backgrounds==4 && m.scene.styles==3 && m.scene.elements==8);
    CHECK(v[0]==100 && v[1]==68 && !v[2] && v[8]==4);
    auto capture = [&](int n, const Frame &frame) {
        std::copy(frame.begin(), frame.end(), shots+n*pixels);
    };
    auto initial = draw();
    capture(0,initial);
    CHECK(initial!=draw(0,1) && initial!=draw(0,0,255,0));
    for (unsigned op=0; op<8; ++op) {
        CHECK(draw(0,0,op)!=initial);
        CHECK(draw(0,0,op,255,m.duration[op])==initial);
    }
    CHECK(player.emit(10,120,169)==0);
    CHECK(v[1]==86);
    CHECK(player.emit(10,120,84)==2);
    CHECK(v[5]==1);
    scene3::remember(packages::settings->row[0]);
    int saved[12];
    std::copy(v,v+12,saved);
    std::fill(v,v+12,0);
    scene3::enter(0);
    CHECK(!player.fault && std::equal(v,v+12,saved));
    CHECK(player.emit(10,120,84)==3);
    CHECK(v[2]==3 && v[0]==0 && v[10]==8 && v[11]==1);
    for (int i=0; i<3; ++i) {
        const int kind = (i+1)%3;
        player.emit(4,0,0);
        CHECK(v[0]==0 && v[3]==kind);
        player.emit(3,0,0);
        CHECK(v[2]==3+i && !v[11]);
        tick(8);
        CHECK(!v[10]);
        player.emit(0,0,0);
        CHECK(v[8]==0 && v[1]>90);
        player.emit(1,0,0);
        tick(4);
        CHECK(v[8]==1);
        if (i==2) capture(3,draw(3,2,1));
        player.emit(7,0,0);
        tick(5);
        CHECK(v[8]==2+3*kind);
        player.emit(5,0,0);
        tick(5);
        CHECK(v[8]==3+3*kind);
        if (i==0) capture(1,draw(1,0,5));
        tick(100);
        CHECK(v[8]==4+3*kind && v[0]==100);
        if (i==1) capture(2,draw(2,1,2));
        player.emit(3,0,0);
        CHECK(v[2]==4+i && v[11]==1);
    }
    for (int i=0; i<10000; ++i) {
        tick(1);
        if (i%4==0) player.emit(esp_random()%11,120,esp_random()%240);
        CHECK(!player.fault && v[0]>=0 && v[0]<=100 && v[1]>=0 && v[1]<=100 && v[8]>=0 && v[8]<=10);
    }
}

// Python 为每个包单独传入字节和解压函数。mode=0 只检查上传是否被接受。
#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C"
#endif
// 驱动真实 Lua 入口和精灵合成路径，为扩展主题提供可复现的时钟和截图。
EXPORT int sceneOpen(const uint8_t *data,unsigned size,Inflate inflate){
    player.release();
    elementink::active={};
    inflateHost=inflate;
    scene3::wall={};
    packages::config={};
    packages::db->data=data;
    packages::db->size=size;
    if(!packages::parse(data,size,packages::db->items[0],true))return 0;
    scene3::enter(0);
    return !player.fault;
}
EXPORT int sceneStep(int event,int timeOfDay,int dt,int x,int y,int *state){
    if(timeOfDay>=0){
        scene3::wall={timeOfDay/3600,timeOfDay/60%60,timeOfDay%60,12,25,5,2026,0};
    }else scene3::wall={};
    player.advance(dt);
    int reply=event<0?-1:player.emit(event,x,y);
    for(unsigned i=0;i<12;i++)state[i]=player.vars[i];
    state[12]=player.ms;
    return player.fault?-2:reply;
}
EXPORT void sceneShot(unsigned bg,unsigned style,int op,unsigned mask,unsigned elapsed,uint16_t *dst){
    auto frame=draw(bg,style,op,mask,elapsed);
    memcpy(dst,frame.data(),frame.size()*2);
}
EXPORT void sceneTint(unsigned id,unsigned variant){elementink::active.set(id,variant);}
EXPORT void sceneEnd(){ elementink::active={};player.release(); }

EXPORT int sceneTest(const uint8_t *data, unsigned size, unsigned mode, Inflate inflate, uint16_t *shots) {
    inflateHost = inflate;
    packages::config = {};
    packages::db->data = data;
    packages::db->size = size;
    if (!packages::parse(data,size,packages::db->items[0],true)) return 0;
    if (!mode) return 1;
    scene3::enter(0);
    CHECK(!player.fault);
    if (mode==1) signalTest();
    else if (mode==2) gardenTest(shots);
    else {
        // 回调中的越界访问应关闭脚本且不提交写入。
        const int before = player.vars[0];
        player.emit(3,0,0);
        CHECK(player.fault==1 && player.vars[0]==before);
    }
    player.release();
    return 1;
}
