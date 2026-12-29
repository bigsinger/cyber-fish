// 在 MSVC 开发环境编译。完整命令见 third_party/lua/README.md。
#include "scenelua.h"
#include <cassert>
#include <cstdio>
#include <string>

using scene3::Script;

static const uint8_t *data(const std::string &s) {
    return reinterpret_cast<const uint8_t*>(s.data());
}

static bool valid(const std::string &source) {
    return scene3::checkScript(data(source), unsigned(source.size()));
}

static bool load(Script &s, const std::string &source) {
    return s.begin(data(source), unsigned(source.size()));
}

static void input() {
    const std::string ok = "function on(e,x,y,t) end";
    assert(!scene3::checkScript(nullptr, 1));
    assert(!valid(""));
    assert(!valid("function on("));
    assert(!valid("local function on() end"));
    assert(!valid("on=4"));
    assert(!valid("on=rand"));
    assert(!valid("set(0,1); " + ok));
    assert(!valid("while true do end " + ok));
    assert(!valid("local x='a' for i=1,32 do x=x..x end " + ok));
    assert(!valid(std::string("\x1bLua\x54") + ok));
    assert(!valid(ok + "--" + std::string(1, '\0')));
    for (const char *bad : {"\x01", "\x7f", "\x80", "\xc0\x80", "\xe0\x80\x80",
                            "\xed\xa0\x80", "\xf0\x80\x80\x80", "\xf4\x90\x80\x80", "\xf1\x90"}) {
        assert(!valid(ok + "--" + bad));
    }
    std::string bom = "\xef\xbb\xbf-- 赛博鱼缸\r\n" + ok;
    bom.resize(8192, ' ');
    assert(valid(bom));
    assert(!valid(bom + " "));
    assert(!valid("local t=" + std::string(1024, '(') + "1" + std::string(1024, ')') + " " + ok));
    assert(valid(ok));
}

static void events() {
    Script s;
    int vars[12] = {1};
    assert(!s.run(9,0,0,0,vars));
    assert(load(s, R"(
        local count=0
        function on(e,x,y,t)
            count=count+1
            set(0,get(0)+1)
            set(1,get(0)+10)
            set(2,e)
            set(3,x)
            set(4,y)
            set(5,t)
            set(6,count)
            set(7,-200)
            set(8,400)
            set(9,32.99)
            set(10,rand(1))
            set(11,rand(8))
        end
    )"));
    for (int e=0; e<=10; ++e) {
        assert(s.run(e, 24, 77, 201, vars));
        assert(vars[0]==2+e && vars[1]==12+e && vars[2]==e);
        assert(vars[3]==24 && vars[4]==77 && vars[5]==201 && vars[6]==1+e);
        assert(vars[7]==0 && vars[8]==255 && vars[9]==32);
        assert(vars[10]==0 && vars[11]>=0 && vars[11]<8);
    }
    assert(!s.run(11,0,0,0,vars));
    assert(!s.run(0,0,0,0,nullptr));
    assert(!load(s,"broken"));
    assert(!s.run(0,0,0,0,vars));
    s.close();
    s.close();
}

static void failures() {
    Script s;
    const int initial[12] = {1,2,3,4,5,6,7,8,9,10,11,12};
    int vars[12];
    memcpy(vars,initial,sizeof vars);
    for (const char *bad : {
            "while true do end",
            "local t={} for i=1,10000 do t[i]=i end",
            "local x='a' for i=1,32 do x=x..x end",
            "local function f() f() end f()",
            "local function f() for i in f do end end f()",
            "local x=1//0", "missing()", "set(12,0)", "set(-1,0)", "get(2.5)",
            "set(1,0/0)", "set(1,1/0)", "set(1,'3')", "set(1,nil)", "get('1')",
            "rand(0)", "rand(-1)", "rand(0.25)", "rand('4')", "rand({})", "rand()"
    }) {
        std::string src = "function on(e) if e==8 then set(0,70) set(11,12) ";
        assert(load(s, src + bad + " end end"));
        assert(!s.run(8,0,0,0,vars));
        assert(!memcmp(vars,initial,sizeof vars));
        assert(!s.run(9,0,0,0,vars));
    }
    assert(load(s, "function on() set(1,99) end"));
    assert(s.run(9,0,0,0,vars) && vars[1]==99);
    assert(load(s, "function on() on=nil end"));
    assert(s.run(0,0,0,0,vars));
    assert(!s.run(1,0,0,0,vars));
}

static void isolation() {
    const std::string src = R"(
        function on(e)
            if _G or _VERSION or assert or print or error or tostring or debug or coroutine or
               string or math or table or utf8 or os or io or package or require or module or
               pcall or xpcall or load or loadfile or dofile or setmetatable or collectgarbage or
               pinMode or digitalWrite or WiFi or Serial or millis then missing() end
            set(3, (get(3)+1)%256)
        end
    )";
    Script s;
    int vars[12]={};
    for(int i=0; i<100; ++i) {
        assert(load(s,src));
        for (int j=0; j<100; ++j) assert(s.run(8,0,0,j,vars));
        s.close();
    }
    assert(vars[3] == 10000%256);
}

int main() {
    input();
    events();
    failures();
    isolation();
    std::puts("Lua 5.4 scene tests passed.");
}
