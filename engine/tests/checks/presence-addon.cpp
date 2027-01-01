// 从项目根目录使用仓库自带的 Lua 5.4 核心，与检查程序一起编译。无需联网或开发板。
#include "../../src/luaheap.h"
extern "C" {
#include "../../third_party/lua/lua.h"
}
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

static LuaHeap heap{};
static lua_State *L;
static unsigned hooks, peak, timers;
static uint32_t now = UINT32_MAX - 3400;
static int rssi,offset;
static bool daily,detail;
static std::string status,gain = "标准";
static void *alloc(void *, void *p, size_t old, size_t n) {
    return heap.resize(p, old, n, 65536);
}
static const char *readChunk(lua_State *, void *p, size_t *n) {
    auto &s = *static_cast<const char **>(p);
    const char *data = s;
    *n = data ? strlen(data) : 0;
    s = nullptr;
    return data;
}
static void event(const char *name, const char *key = "") {
    hooks = 0;
    lua_getglobal(L, "on_event");
    lua_pushstring(L, name);
    lua_pushstring(L, key);
    lua_pushstring(L, "");
    if (lua_pcall(L, 3, 0, 0) != LUA_OK) {
        fprintf(stderr, "%s failed: %s\n", name, lua_tostring(L,-1));
        abort();
    }
    assert(hooks < 192);
    if (peak < hooks) peak = hooks;
}
static void tick(int value=-55, uint32_t elapsed=400) {
    now+=elapsed;rssi=value;
    event("timer");
    ++timers;
}
static bool shown(const char *p){return status.find(p)!=std::string::npos;}
static std::string endLine(){
    auto pos=status.rfind(' ');
    assert(pos!=std::string::npos);
    return status.substr(pos+1);
}
static std::string repeat(int n, const char *p){
    std::string s;
    while(n-->0)s+=p;
    return s;
}

int main() {
    std::ifstream f("addons/presence/main.lua",std::ios::binary);
    std::string src((std::istreambuf_iterator<char>(f)), {});
    assert(f && !src.empty() && src.size() <= 12288);
    L = lua_newstate(alloc,nullptr);
    assert(L);
    lua_sethook(L,[](lua_State *, lua_Debug *) { ++hooks; },LUA_MASKCOUNT,64);
    lua_createtable(L,0,14);
    auto api = [](const char *key, lua_CFunction fn) {
        lua_pushcfunction(L, fn);
        lua_setfield(L, -2, key);
    };
    api("get", [](lua_State *) {
        auto key=lua_tostring(L,1);
        if(!strcmp(key,"sensitivity"))lua_pushstring(L,gain.c_str());
        else if(!strcmp(key,"range"))lua_pushstring(L,daily?"24 小时":"1 小时");
        else if(!strcmp(key,"detail"))lua_pushboolean(L,detail);
        else {assert(!strcmp(key,"offset"));lua_pushinteger(L,offset);}
        return 1;
    });
    api("system",[](lua_State *){
        assert(!strcmp(lua_tostring(L,1),"rssi"));
        if(rssi)lua_pushinteger(L,rssi);else lua_pushnil(L);
        return 1;
    });
    for (auto name: {"clock","message","sound","radio","stop_radio","theme","asset","fetch","value"})
        api(name,[](lua_State*){abort();return 0;});
    api("status", [](lua_State *) {
        status = lua_tostring(L,1);
        assert(status.size() <= 192);
        return 0;
    });
    api("timer", [](lua_State *) {assert(lua_tointeger(L,1)==400 && lua_toboolean(L,2));return 0;});
    api("now", [](lua_State *) {lua_pushinteger(L,now);return 1;});
    lua_setglobal(L, "box");
    // 与宿主同样在保护调用中解析脚本，覆盖 Lua 核心的 C 栈限制。
    lua_pushcfunction(L, [](lua_State *vm) {
        const char *source = static_cast<const char*>(lua_touserdata(vm,1));
        if (lua_load(vm,readChunk,&source,"=plugin","t") != LUA_OK) return lua_error(vm);
        lua_call(vm,0,0);
        return 0;
    });
    lua_pushlightuserdata(L,const_cast<char*>(src.c_str()));
    if (lua_pcall(L,1,0,0) != LUA_OK) {
        fprintf(stderr,"load: %s\n",lua_tostring(L,-1));return 1;
    }
    assert(hooks<512);
    event("start");
    tick(0);assert(shown("等待"));
    for(int i=0;i<25;++i)tick();
    assert(shown("校准"));
    for(int i=0;i<15;++i)tick();
    assert(shown("信号平稳")&&shown("0/100")&&shown("60s")&&shown("1h"));
    tick(-38);assert(shown("短暂波动"));
    for(int i=0;i<15;++i){tick();assert(!shown("反复"));}
    for(int i=0;i<15;++i)tick((i&1)?-71:-53);
    assert(shown("反复扰动"));
    gain="高";event("change","sensitivity");
    for(int i=0;i<25;++i)tick();
    assert(shown("平稳"));
    event("button","calibrate");tick();assert(shown("校准"));
    for(int i=0;i<50;++i)tick();
    daily=true;event("change","range");tick();assert(shown("24h"));
    detail=true;event("change","detail");tick();assert(shown("1m"));
    offset=1420;event("change","offset");tick();assert(endLine()==repeat(20,"·"));
    // 对齐到整分钟。24 小时中第 2 分钟缺样，其他时间保持稳定。
    while(timers%150)tick();
    tick(0);
    for(int i=1;i<150;++i)tick(0);
    for(int i=150;i<215850;++i)tick();
    assert(endLine()==std::string("▁·")+repeat(18,"▁"));
    for(int i=0;i<310;++i)tick();
    assert(endLine()==repeat(20,"▁"));
    daily=false;offset=59;event("change","range");tick();
    assert(shown("3s")&&endLine()==repeat(20,"▁"));
    offset=0;event("change","offset");
    // 多种长暂停，含跨日、毫秒回绕和边界前一格，不得把空缺算作 0。
    for(unsigned dt: {3599000u,86300000u,86401000u,0xfffffe00u}){
        tick(0,dt);
        assert(shown("等待")&&endLine()==repeat(20,"·"));
        for(int i=0;i<60;++i)tick();
    }
    event("stop");
    lua_close(L);
    assert(!heap.used);
    printf("RSSI addon: %u ticks, peak %u B, max %u VM hooks/192\n",timers,heap.peak,peak);
}
