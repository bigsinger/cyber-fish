// 独立的 Lua 接口与 SCN3 联调测试。编译命令见 docs/development/3.4Lua接口.md。
#include <cassert>
#include <cstdio>
#include <string>
#include <thread>
#include "scenelua.h"

namespace packages {
#include "scenereader.h"
#include "sceneformat.h"
}
#define CYBER_SCENE_LUA
static unsigned esp_random() { return 0; }
#include "scenecore.h"

using scene3::Script;

static bool load(Script &s, const std::string &source) {
    return s.begin(reinterpret_cast<const uint8_t*>(source.data()), unsigned(source.size()));
}

static void dispatch() {
    Script s;
    for (const char *src : {
            "function init() end", "function step() end", "local function on_enter() end",
            "on=4 function on_tick() end", "on_action=scene.state.get",
            "on_tap=0 function on_tick() end", "on_tick=false", "on_enter=rand",
            "scene.event.id() function on_enter() end", "scene.state.add(0,1) function on_tick() end"
    }) assert(!load(s, src));
    int v[12] = {}, cue = -1;
    // 旧 on 始终优先，旧脚本同名的全局变量或辅助函数无需改名。
    assert(load(s, R"(
        on_action = {}
        function on_tap() missing() end
        function on(e,x,y,t) set(0, get(0)+1) return e-4 end
    )"));
    assert(s.run(10,1,2,3,v,&cue) && cue==6 && v[0]==1);
    assert(s.run(4,1,2,3,v,&cue) && cue==-1 && v[0]==2);
    assert(load(s, "function on_tick(t) set(0,t) end"));
    for (int e=0; e<=10; ++e) {
        assert(s.run(e,18,71,42,v,&cue));
        assert(v[0]==(e<8 ? 2 : 42) && cue==-1);
    }
    assert(load(s, R"(
        local e,s = scene.event,scene.state
        function on_enter(arg)
            if arg or e.id()~=e.ENTER or scene.VERSION~=304 or
               scene.WIDTH~=240 or scene.HEIGHT~=240 then missing() end
            s.set(0,0)
        end
        function on_action(id,x,y,t)
            local a,b = e.xy()
            if id~=e.id() or x~=a or y~=b or t~=scene.time.tick() or
               e.circle(x,y,1) or e.rect(x,y,3,4) then missing() end
            s.add(0,1)
            s.set(1,id)
            return 2
        end
        function on_tick(t)
            if e.id()~=e.TICK or t~=scene.time.tick() then missing() end
            s.set(2,t)
        end
        function on_tap(x,y,t)
            if e.id()~=e.TAP or t~=9 or x~=3 or y~=4 then missing() end
            if not e.circle(0,0,5) or e.circle(0,0,4) or
               not e.rect(3,4,1,1) or e.rect(0,0,3,5) or e.rect(0,0,4,4) then missing() end
            return scene.math.clamp(12,0,7)
        end
    )"));
    assert(s.run(9,120,120,0,v) && v[0]==0);
    for (int i=0; i<8; ++i) {
        assert(s.run(i,34,21,17,v,&cue));
        assert(v[0]==i+1 && v[1]==i && cue==-1);
    }
    assert(s.run(8,120,120,17,v) && v[2]==17);
    assert(s.run(10,3,4,9,v,&cue) && cue==7);
}

static void helpers() {
    Script s;
    int v[12] = {};
    assert(load(s, R"(
        local st,r,m,t = scene.state,scene.rng,scene.math,scene.time
        if t.ms()~=0 or t.tick()~=0 or t.wall() then missing() end
        function on(e,x,y,tick)
            if st.get~=get or st.set~=set or r.below~=rand or t.ms~=elapsed_ms or
               t.wall~=walltime or t.tick()~=tick or t.ms()~=12345 then missing() end
            local h,n,s,month,day,week,year = t.wall()
            if e==9 then
                if h then missing() end
            elseif h~=0 or n~=27 or s~=59 or month~=11 or day~=22 or week~=0 or year~=2026 then
                missing()
            end
            st.set(0,0)
            if st.cycle(0,8,-1)~=7 or st.cycle(0,8)~=0 or st.cycle(0,256,-2147483648)~=0 or
               st.add(0,300)~=255 or st.add(0,-20.1)~=234 or st.add(0,-300)~=0 then missing() end
            for i=1,20 do
                local v = r.range(-7,3)
                if v < -7 or v > 3 or r.below(1)~=0 or r.range(-1,-1)~=-1 or
                   r.chance(0) or not r.chance(100) then missing() end
                v = r.range(-2147483648,2147483647)
                if v < -2147483648 or v > 2147483647 then missing() end
            end
            if m.round(m.sin(m.pi/2))~=1 or m.round(m.cos(m.pi))~=-1 or
               m.round(m.atan2(1,0)*180/m.pi)~=90 or m.sqrt(49)~=7 or
               m.round(-1.5)~=-2 or m.round(2.5)~=3 or m.clamp(-2,-1,1)~=-1 or
               m.lerp(1,5,.25)~=2 or m.lerp(5,1,-1)~=5 or m.lerp(5,1,2)~=1 then missing() end
            set(0,42)
        end
    )"));
    scene3::WallTime clock = {0,27,59,11,22,0,2026,345};
    assert(s.run(9,0,0,12,v,nullptr,12345) && v[0]==42);
    assert(s.run(8,0,0,12,v,nullptr,12345,&clock));
    Script other;
    assert(load(other,"function on_enter() scene.time=nil scene.state.get=nil end"));
    assert(other.run(9,0,0,0,v));
    assert(s.run(8,0,0,12,v,nullptr,12345,&clock));
}

// 对照同一帧的实际 C++ 精灵位置、帧序号。覆盖周期边界和长时间运行。
static void animation() {
    Script s;
    assert(load(s, R"(
        local a=scene.anim
        function on_tap(x,y,tick)
            local px,py=a.orbit(120,119,47,-23,1199,91)
            if not scene.event.circle(px,py,0) then missing() end
            set(0,a.frame(7,127,91))
            set(1,a.phase(4000,128)*100)
            return 3
        end
    )"));
    static uint16_t screen[240*240];
    const uint16_t tiles[] = {0,1,2,3,4,5,6};
    uint8_t sprite[30] = {};
    sprite[4]=sprite[6]=1;
    sprite[8]=120; sprite[10]=119; sprite[12]=7;
    sprite[20]=1; sprite[21]=91; sprite[22]=47;
    sprite[24]=uint8_t(-23); sprite[25]=255;
    sprite[26]=1199%256; sprite[27]=1199/256; sprite[28]=127;
    int v[12]={}, x, y, cue;
    for (unsigned ms : {0u,1u,126u,127u,1198u,1199u,2000u,4025u,1000200100u,UINT32_MAX}) {
        scene3::spritePosition(sprite,ms,0,x,y);
        scene3::blitSprite<false>(sprite,tiles,screen,x,y,ms,255);
        assert(s.run(10,x,y,int(ms/1000),v,&cue,ms));
        assert(v[0]==screen[y*240+x] && cue==3);
        if (ms==0) assert(v[1]==50);
        if (ms==2000) assert(v[1]==0);
    }
}

static void rejected() {
    Script s;
    int v[12]={1,2,3};
    for (const char *bad : {
        "st.get('1')", "st.add(12,1)", "st.add(0,0/0)", "st.cycle(0,0)", "st.cycle(2,257)",
        "st.cycle(0,2,-1.5)", "r.range(3,2)", "r.range(-2147483649,0)", "r.chance(101)",
        "m.sqrt(-1)", "m.clamp(0,5,4)", "m.sin(0/0)", "m.round(1e100)", "m.cos('1')",
        "e.rect(0,0,-2,9)", "e.circle(1,2,1/0)", "a.phase(0)", "a.frame(0,10)",
        "a.frame(3,1,-1)", "a.orbit(1,1,512,513,1200)", "a.orbit(1,1,1,1,10,256)",
        "while true do st.add(0,1) end", "local a={} for i=1,10000 do a[i]=i end",
        "pcall(st.get,0)", "scene.io.open('x')", "scene.net.wifi()", "scene.math.random()"
    }) {
        const std::string src = R"(
            local st,r,m,e,a = scene.state,scene.rng,scene.math,scene.event,scene.anim
            function on_tap() st.add(0,25) st.set(2,7)
        )";
        int cue=5;
        assert(load(s,src + bad + "\nend"));
        assert(!s.run(10,0,0,0,v,&cue));
        assert(v[0]==1 && v[1]==2 && v[2]==3 && cue==5);
        assert(!s.run(10,0,0,0,v));
    }
}

static void rules() {
    scene3::Player p;
    packages::SceneInfo info={};
    info.script.bytes=1; info.rules=1;
    uint8_t bytes[512]={};
    const uint8_t rule[]={10,255,0,0,0,1,1,100};
    memcpy(bytes+info.offset(),rule,sizeof(rule));
    p.program=bytes;
    p.info=&info;
    assert(load(p.script,R"(
        function on_tap()
            scene.state.add(0,50)
            scene.state.set(12,0)
        end
    )"));
    assert(p.emit(10,0,0)==-1 && p.fault==1 && p.vars[0]==1);
    assert(p.emit(10,0,0)==-1 && p.vars[0]==2);
}

static unsigned samples;
static void sample(scene3::SystemInfo &v) {
    ++samples;
    v.appId="sample.signal";
    v.fps=24.5f; v.presentFps=23.25f; v.spiMs=13.5f; v.renderMs=6.25f;
    v.spiHz=40000000; v.freeDramKB=55; v.freePsramKB=2068;
    v.brightness=80; v.brightnessSupported=true; v.clockValid=true;
}

static void systemSnapshots() {
    Script s;
    scene3::systemSampler = sample;
    assert(load(s, R"(
        local sys1 = scene.sys
        local c = sys1.capabilities()
        local top = sys1.info()
        if sys1~=sys or sys.fps or sys.gpio or sys.net or sys.file or sys.wifi or
           c.apiVersion~="3.4" or c.panel~="st7789" or c.width~=240 or c.height~=240 or
           not c.scene or not c.scx1 or not c.fx01 or c.net~=false or c.fpsControl~=false or
           c.stateSlots~=12 or c.maxSprites~=160 or c.maxRules~=64 or c.scriptBytes~=8192 or
           c.luaLimitBytes~=98304 or c.instructionLimit~=16384 or c.wallClock or
           top.loadedOk or top.clockValid or top.appId~="" or top.fps~=0 then missing() end
        c.width = 0
        function on_tick()
            local info=sys.info()
            local cap=sys.capabilities()
            if cap.width~=240 or not cap.wallClock or not info.loadedOk or
               info.apiVersion~="3.4" or info.lastErr~="" or info.appId~="sample.signal" or
               info.fps~=24.5 or info.presentFps~=23.25 or info.spiMs~=13.5 or
               info.renderMs~=6.25 or info.spiHz~=40000000 or info.freeDramKB~=55 or
               info.freePsramKB~=2068 or not info.brightnessSupported or info.brightness~=80 or
               not info.clockValid or info.luaUsedBytes<=0 or info.luaLimitBytes~=98304 or
               info.luaPeakBytes<info.luaUsedBytes or info.lastUs<0 then missing() end
            info.brightness=0
        end
    )"));
    assert(samples==0);
    scene3::WallTime clock={0,0,0,12,31,4,2026,500};
    int v[12]={};
    for (int i=0;i<500;++i) assert(s.run(8,120,120,i,v,nullptr,i*1000,&clock));
    const auto stats=s.stats();
    assert(samples==500 && stats.usedBytes>0 && stats.peakBytes>=stats.usedBytes);
    assert(stats.peakBytes<=98304 && !strcmp(stats.error,"none"));
    s.close();
    assert(s.stats().usedBytes==0 && s.stats().peakBytes==stats.peakBytes);
    scene3::systemSampler=nullptr;
}

static void voiceCommands() {
    Script s;
    int v[12] = {};
    static std::string last;
    static int calls;
    static bool accept;
    // 无语音驱动时，与受理失败一样返回布尔值，不关闭虚拟机。
    assert(load(s, R"(
        function on_tick()
            if voice.available() ~= false or voice.say("测试") ~= false then missing() end
        end
    )"));
    assert(s.run(8,0,0,0,v));
    scene3::voiceSay = [](const char *text, size_t n) {
        last.assign(text,n);
        ++calls;
        return accept;
    };
    // 官方模式没有自定义文本合成能力，即使有网络问答也不宣告朗读可用。
    scene3::voiceReady = [](){return false;};
    assert(load(s, "function on_tick() if voice.available() then missing() end end"));
    assert(s.run(8,0,0,0,v));
    scene3::voiceReady = [](){return true;};
    accept = true;
    const std::string script = R"(
        if voice.say("仅检查上传") ~= false or voice.url or voice.token or voice.set or voice.net then missing() end
        function on_tap()
            if voice.available() ~= true then missing() end
            local function reject(...)
                if voice.say(...) ~= false then missing() end
            end
            reject() reject(nil) reject(7) reject(false) reject({}) reject("双参数","地址")
            reject("") reject("   　") reject("\u{a0}\u{2003}")
            reject("a\0b") reject("\x1b") reject("a\nb") reject("\t") reject("\r") reject("\x7f")
            reject("\u{0085}") reject("\u{200b}") reject("a\u{2028}b") reject("\u{202e}") reject("\u{feff}")
            reject("\x80") reject("\xc0\x80") reject("\xc2") reject("\xc3a")
            reject("\xe0\x80\x80") reject("\xed\xa0\x80") reject("\xf1\x90")
            reject("\xf0\x80\x80\x80") reject("\xf4\x90\x80\x80") reject("\xff")
            local line = "好"
            for i=2,80 do line = line.."好" end
            reject(line.."a")
            set(0, voice.say(line) and 1 or 0)
            reject("同一事件不能重复提交")
        end
        function on_action()
            if not voice.say("你好，月亮！\u{1f319}") then missing() end
        end
    )";
    assert(scene3::checkScript(reinterpret_cast<const uint8_t*>(script.data()),unsigned(script.size())));
    assert(load(s,script) && calls==0);
    assert(s.run(10,0,0,0,v) && calls==1 && v[0]==1 && last.size()==240);
    std::string expected;
    for (int i=0;i<80;++i) expected += "好";
    assert(last==expected);
    accept = false;
    assert(s.run(10,0,0,0,v) && calls==2 && v[0]==0);
    accept = true;
    assert(s.run(0,0,0,0,v) && calls==3 && last=="你好，月亮！\xf0\x9f\x8c\x99");
    scene3::voiceReady = nullptr;
    scene3::voiceSay = nullptr;
    assert(load(s,"function on_enter() if voice.say('未注册') then missing() end end"));
    assert(s.run(9,0,0,0,v) && calls==3);
}

static void budgets() {
    Script s, other;
    int v[12]={};
    assert(load(s, R"(
        if sys.budget()~=16384 or sys.budget(90000)~=16384 or sys.budget(513)~=512 or
           sys.budget(-1)~=256 or sys.budget(16384)~=256 then missing() end
        local n=0
        for i=1,2000 do n=n+i end
        function on_tick(t)
            if sys.budget()~=16384 then missing() end
            if t==0 then set(0,1) return end
            for i=1,2000 do n=n+i end
            sys.budget(256)
            for i=1,2000 do n=n+i end
            set(0,2)
        end
    )"));
    assert(load(other,"function on_enter() if sys.budget()~=16384 then missing() end end"));
    assert(other.run(9,0,0,0,v));
    assert(s.run(9,0,0,0,v) && s.stats().nextBudget==256); // 缺少入口，保留预约
    assert(s.run(8,0,0,0,v) && v[0]==1 && s.stats().nextBudget==16384);
    assert(s.run(8,0,0,1,v) && v[0]==2 && s.stats().nextBudget==256);
    assert(!s.run(8,0,0,2,v) && v[0]==2);
    assert(!strcmp(s.stats().error,"instructions") && !s.stats().usedBytes);
    assert(!load(s,"") && !strcmp(s.stats().error,"source") && !s.stats().peakBytes);
    assert(!load(s,"function on(") && !strcmp(s.stats().error,"syntax"));
    assert(!load(s,"on=1") && !strcmp(s.stats().error,"callback"));
    assert(!load(s,"sys.budget('2')") && !strcmp(s.stats().error,"runtime"));
    assert(!load(s,"sys.budget(0.5)") && !strcmp(s.stats().error,"runtime"));
    assert(!load(s,"local a='a' for i=1,32 do a=a..a end") && !strcmp(s.stats().error,"memory"));
    // 模拟采样函数耗时，检查 C 返回后仍受原墙钟预算约束。
    scene3::systemSampler=[](scene3::SystemInfo &) {
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    };
    assert(load(s, "function on_enter() set(0,9) sys.budget(999999) sys.info() end"));
    assert(!s.run(9,0,0,0,v) && v[0]==2);
    const auto st=s.stats();
    assert(st.lastUs>=20000 && !strcmp(st.error,"timeout") && !st.usedBytes && st.peakBytes>0);
    scene3::systemSampler=nullptr;
    assert(load(s,"function on_enter() end") && !strcmp(s.stats().error,"none"));
    assert(s.stats().nextBudget==16384 && !s.stats().lastUs);
}

int main() {
    dispatch();
    helpers();
    animation();
    rejected();
    rules();
    systemSnapshots();
    voiceCommands();
    budgets();
    std::puts("Lua scene API tests passed.");
}
