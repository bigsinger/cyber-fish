#pragma once
// 在 scene3::Script 的 private 区内包含。只从当前请求取值，不持有脚本或事件指针。
static lua_Integer whole(lua_State *L, int index, lua_Integer lo, lua_Integer hi) {
    if (lua_type(L, index) != LUA_TNUMBER) return fail(L);
    int exact;
    lua_Integer v = lua_tointegerx(L, index, &exact);
    if (!exact || v < lo || v > hi) return fail(L);
    return v;
}

static lua_Number number(lua_State *L, int index) {
    if (lua_type(L, index) != LUA_TNUMBER) return fail(L);
    lua_Number v = lua_tonumber(L, index);
    if (!(v >= -DBL_MAX && v <= DBL_MAX)) return fail(L);
    return v;
}

static int pushNumber(lua_State *L, lua_Number v) {
    if (!(v >= -DBL_MAX && v <= DBL_MAX)) return fail(L);
    lua_pushnumber(L, v);
    return 1;
}

static int pushInt(lua_State *L, lua_Integer v) {
    lua_pushinteger(L, v);
    return 1;
}

static int eventId(lua_State *L) {
    if (!request(L).vars) return fail(L);
    return pushInt(L, request(L).args[0]);
}

static int eventXY(lua_State *L) {
    const Request &r = request(L);
    if (!r.vars) return fail(L);
    lua_pushinteger(L, r.args[1]);
    lua_pushinteger(L, r.args[2]);
    return 2;
}

static int hitTest(lua_State *L, bool rect) {
    const Request &r = request(L);
    if (!r.vars) return fail(L);
    const lua_Number dx = r.args[1] - number(L, 1), dy = r.args[2] - number(L, 2);
    const lua_Number w = number(L, 3), h = rect ? number(L, 4) : w;
    if (w < 0 || h < 0 || w > 32767 || h > 32767) return fail(L);
    const bool hit = rect ? dx >= 0 && dx < w && dy >= 0 && dy < h
                          : dx >= -w && dx <= w && dy >= -w && dy <= w && dx*dx + dy*dy <= w*w;
    lua_pushboolean(L, r.args[0] == 10 && hit);
    return 1;
}

static int hitCircle(lua_State *L) { return hitTest(L, false); }
static int hitRect(lua_State *L) { return hitTest(L, true); }

static int eventTick(lua_State *L) {
    return pushInt(L, request(L).args[3]);
}

static int addVar(lua_State *L) {
    const int i = slot(L);
    int &v = request(L).vars[i];
    v = byteValue(v + number(L, 2));
    return pushInt(L, v);
}

static int cycleVar(lua_State *L) {
    const int i = slot(L);
    int &v = request(L).vars[i];
    int n = int(whole(L, 2, 1, 256));
    int delta = lua_isnoneornil(L, 3) ? 1 : int(whole(L, 3, INT32_MIN, INT32_MAX) % n);
    v = (v + n + delta) % n;
    return pushInt(L, v);
}

static int randomRange(lua_State *L) {
    const lua_Integer lo = whole(L, 1, INT32_MIN, INT32_MAX);
    const lua_Integer hi = whole(L, 2, lo, INT32_MAX);
    return pushInt(L, lo + drawBelow(L, hi - lo + 1));
}

static int randomChance(lua_State *L) {
    const lua_Integer percent = whole(L, 1, 0, 100);
    lua_pushboolean(L, drawBelow(L, 100) < percent);
    return 1;
}

static int clampValue(lua_State *L) {
    const lua_Number v = number(L, 1), lo = number(L, 2), hi = number(L, 3);
    if (lo > hi) return fail(L);
    // 直接压入原参数，保留整数类型，便于把限幅后的动作编号用作点击反馈。
    lua_pushvalue(L, v < lo ? 2 : v > hi ? 3 : 1);
    return 1;
}

static int lerpValue(lua_State *L) {
    const lua_Number a = number(L, 1), b = number(L, 2), t = number(L, 3);
    return pushNumber(L, t <= 0 ? a : t >= 1 ? b : a*(1-t) + b*t);
}

static int roundValue(lua_State *L) {
    const lua_Number v = (round)(number(L, 1));
    if (v < INT32_MIN || v > INT32_MAX) return fail(L);
    return pushInt(L, lua_Integer(v));
}

static int sinValue(lua_State *L) { return pushNumber(L, (sin)(number(L, 1))); }
static int cosValue(lua_State *L) { return pushNumber(L, (cos)(number(L, 1))); }
static int sqrtValue(lua_State *L) {
    const lua_Number v = number(L, 1);
    return v < 0 ? fail(L) : pushNumber(L, (sqrt)(v));
}
static int angleValue(lua_State *L) {
    return pushNumber(L, (atan2)(number(L, 1), number(L, 2)));
}

// 与 scenesprites.h 相同的 1/256 圈偏移和场景毫秒快照。只在事件内采样。
static float phaseOffset(lua_State *L, int index) {
    return lua_isnoneornil(L, index) ? 0 : int(whole(L, index, 0, 255)) / 256.f;
}

static float cyclePhase(lua_State *L, int index) {
    const unsigned period = unsigned(whole(L, index, 1, 60000));
    float f = float(request(L).ms % period) / period + phaseOffset(L, index + 1);
    return f >= 1 ? f - 1 : f;
}

static int animPhase(lua_State *L) {
    return pushNumber(L, cyclePhase(L, 1));
}

static int animFrame(lua_State *L) {
    const unsigned count = unsigned(whole(L, 1, 1, 256));
    const unsigned interval = unsigned(whole(L, 2, 1, 60000));
    const unsigned age = request(L).ms;
    const float offset = float(age % interval) / interval + phaseOffset(L, 3)*count;
    return pushInt(L, ((age / interval) + unsigned(offset)) % count);
}

static int animOrbit(lua_State *L) {
    const int x = int(whole(L, 1, -512, 512)), y = int(whole(L, 2, -512, 512));
    const int dx = int(whole(L, 3, -512, 512)), dy = int(whole(L, 4, -512, 512));
    const float rad = cyclePhase(L, 5) * 6.28318530718f;
    lua_pushinteger(L, x + lroundf(dx * sinf(rad)));
    lua_pushinteger(L, y + lroundf(dy * cosf(rad)));
    return 2;
}

struct Binding { const char *key; lua_CFunction fn; };

template<size_t N>
static void newGroup(lua_State *L, const Binding (&bindings)[N], int extra=0) {
    lua_createtable(L, 0, int(N)+extra);
    for (const auto &entry : bindings) {
        lua_pushcfunction(L, entry.fn);
        lua_setfield(L, -2, entry.key);
    }
}

static void constant(lua_State *L, const char *name, int value) {
    lua_pushinteger(L, value);
    lua_setfield(L, -2, name);
}

static void flag(lua_State *L, const char *name, bool value) {
    lua_pushboolean(L, value);
    lua_setfield(L, -2, name);
}

static void metric(lua_State *L, const char *name, lua_Number value) {
    lua_pushnumber(L, value);
    lua_setfield(L, -2, name);
}

static void labelValue(lua_State *L, const char *name, const char *value) {
    lua_pushstring(L, value ? value : "");
    lua_setfield(L, -2, name);
}

static int capabilities(lua_State *L) {
    lua_createtable(L, 0, 32);
    labelValue(L, "apiVersion", "3.4");
    labelValue(L, "panel", "st7789");
    constant(L, "width", 240);
    constant(L, "height", 240);
    flag(L, "scene", true);
    flag(L, "fx01", true);
    flag(L, "scx1", true);
    flag(L, "wallClock", request(L).clock != nullptr);
    constant(L, "stateSlots", 12);
    constant(L, "maxSprites", 160);
    constant(L, "maxRules", 64);
    constant(L, "scriptBytes", 8192);
    constant(L, "luaLimitBytes", heapLimit);
    constant(L, "instructionLimit", instructionLimit);
    static const char *const unavailable[] = {
        "gfx","holo","aquarium","aquaNvs","kv","net","weather","audio","imu",
        "album","lyric","todo","progmemTex","fwPaths","fwSkyline","windRender","fpsControl"
    };
    for (const char *name : unavailable) flag(L, name, false);
    return 1;
}

static int systemInfo(lua_State *L) {
    const Request &r = request(L);
    SystemInfo v;
    if (r.vars && systemSampler) systemSampler(v);
    const ScriptStats s = r.script->stats();
    lua_createtable(L, 0, 28);
    labelValue(L, "apiVersion", "3.4");
    labelValue(L, "version", "3.4");
    labelValue(L, "appId", v.appId);
    flag(L, "loadedOk", r.vars != nullptr);
    labelValue(L, "lastErr", "");
    metric(L, "fps", v.fps);
    metric(L, "presentFps", v.presentFps);
    metric(L, "spiMs", v.spiMs);
    metric(L, "renderMs", v.renderMs);
    constant(L, "spiHz", v.spiHz);
    constant(L, "freeDramKB", v.freeDramKB);
    constant(L, "freePsramKB", v.freePsramKB);
    constant(L, "luaUsedBytes", s.usedBytes);
    constant(L, "luaPeakBytes", s.peakBytes);
    constant(L, "luaLimitBytes", heapLimit);
    constant(L, "lastUs", s.lastUs);
    constant(L, "brightness", v.brightness);
    flag(L, "brightnessSupported", v.brightnessSupported);
    flag(L, "clockValid", systemSampler ? v.clockValid : r.clock && r.clock->year);
    constant(L, "targetFps", 0);
    constant(L, "freeFfatKB", 0);
    constant(L, "volume", 0);
    constant(L, "powerMode", 0);
    flag(L, "muted", false);
    flag(L, "dnd", false);
    flag(L, "usb", false);
    return 1;
}

static int budget(lua_State *L) {
    Script &s = *request(L).script;
    if (!lua_isnoneornil(L, 1)) {
        lua_Integer n = whole(L, 1, LUA_MININTEGER, LUA_MAXINTEGER);
        if (n < 256) n = 256;
        if (n < s.nextBudget) s.nextBudget = unsigned(n) / step * step;
    }
    return pushInt(L, s.nextBudget);
}

// 只暴露文本入队。无网络配置、URL、凭据或设备指针。顶层/上传校验一律不可入队。
static int hasLocalSpeech(lua_State *L) {
#ifdef CYBERBOX_VOICE
    lua_pushboolean(L,speechBridge::available());
#else
    lua_pushboolean(L,0);
#endif
    return 1;
}
static int localSpeech(lua_State *L) {
    bool accepted=false;
#ifdef CYBERBOX_VOICE
    Request &r=request(L);
    if(r.vars&&!r.voiceSubmitted&&lua_gettop(L)==1&&lua_type(L,1)==LUA_TSTRING){
        size_t n;
        const char *s=lua_tolstring(L,1,&n);
        if(n&&n<=180&&plainText((const uint8_t*)s,unsigned(n),true)&&microsNow()<r.script->deadline){
            r.voiceSubmitted=true;
            accepted=speechBridge::request(s,false);
        }
    }
#endif
    lua_pushboolean(L,accepted);
    return 1;
}
static int voiceAvailable(lua_State *L) {
    lua_pushboolean(L, voiceSay && (!voiceReady||voiceReady()));
    return 1;
}

static int speakText(lua_State *L) {
    Request &r = request(L);
    bool accepted = false;
    if (voiceSay && r.vars && !r.voiceSubmitted && lua_gettop(L) == 1 &&
        lua_type(L, 1) == LUA_TSTRING) {
        size_t n;
        const char *text = lua_tolstring(L, 1, &n);
        if (n && n <= 240 && plainText(reinterpret_cast<const uint8_t *>(text), unsigned(n), true) &&
            microsNow() < r.script->deadline) {
            // 每个事件只向宿主提交一次，是否受理还取决于语音开关、队列和免打扰策略。
            r.voiceSubmitted = true;
            accepted = voiceSay(text, n);
        }
    }
    lua_pushboolean(L, accepted);
    return 1;
}

static int systemAlias(lua_State *L) {
    if (lua_type(L, 2) != LUA_TSTRING) return 0;
    size_t len;
    const char *key = lua_tolstring(L, 2, &len);
    if (len != 3 || memcmp(key, "sys", 3)) return 0;
    lua_getglobal(L, "sys");
    return 1;
}

// 只在首次读取对应全局时创建表，旧玩法仅付出一个小型元表的开销。
static int lookupScene(lua_State *L) {
    if (lua_type(L, 2) != LUA_TSTRING) return 0;
    size_t len;
    const char *key = lua_tolstring(L, 2, &len);
    if (len == 3 && !memcmp(key, "sys", 3)) {
        static const Binding system[] = {
            {"capabilities",capabilities}, {"info",systemInfo}, {"budget",budget}
        };
        newGroup(L, system);
        lua_pushvalue(L, -1);
        lua_setfield(L, 1, "sys");
        return 1;
    }
    if (len == 3 && !memcmp(key,"tts",3)) {
        static const Binding speech[]={{"available",hasLocalSpeech},{"say",localSpeech}};
        newGroup(L,speech);
        lua_pushvalue(L,-1);
        lua_setfield(L,1,"tts");
        return 1;
    }
    if (len == 5 && !memcmp(key, "voice", 5)) {
        static const Binding speech[] = {{"say",speakText}, {"available",voiceAvailable}};
        newGroup(L, speech);
        lua_pushvalue(L, -1);
        lua_setfield(L, 1, "voice");
        return 1;
    }
    if (len != 5 || memcmp(key, "scene", 5)) return 0;

    static const Binding events[] = {{"id",eventId}, {"xy",eventXY},
                                     {"circle",hitCircle}, {"rect",hitRect}};
    static const Binding state[] = {{"get",readVar}, {"set",writeVar},
                                    {"add",addVar}, {"cycle",cycleVar}};
    static const Binding times[] = {{"ms",elapsedMs}, {"tick",eventTick}, {"wall",localTime}};
    static const Binding rng[] = {{"below",randomBelow}, {"range",randomRange}, {"chance",randomChance}};
    static const Binding math[] = {{"clamp",clampValue}, {"lerp",lerpValue}, {"round",roundValue},
                                   {"sin",sinValue}, {"cos",cosValue}, {"sqrt",sqrtValue}, {"atan2",angleValue}};
    static const Binding anim[] = {{"phase",animPhase}, {"frame",animFrame}, {"orbit",animOrbit}};
    lua_createtable(L, 0, 9);
    constant(L, "VERSION", 304);
    constant(L, "WIDTH", 240);
    constant(L, "HEIGHT", 240);
    newGroup(L, events, 3);
    constant(L, "TICK", 8);
    constant(L, "ENTER", 9);
    constant(L, "TAP", 10);
    lua_setfield(L, -2, "event");
    newGroup(L, state);
    lua_setfield(L, -2, "state");
    newGroup(L, times);
    lua_setfield(L, -2, "time");
    newGroup(L, rng);
    lua_setfield(L, -2, "rng");
    newGroup(L, math, 1);
    lua_pushnumber(L, 3.141592653589793);
    lua_setfield(L, -2, "pi");
    lua_setfield(L, -2, "math");
    newGroup(L, anim);
    lua_setfield(L, -2, "anim");
    lua_pushvalue(L, -1);
    lua_setfield(L, 1, "scene");
    lua_createtable(L, 0, 1);
    lua_pushcfunction(L, systemAlias);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    return 1;
}

static void registerScene(lua_State *L) {
    lua_pushglobaltable(L);
    lua_createtable(L, 0, 1);
    lua_pushcfunction(L, lookupScene);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    lua_pop(L, 1);
}
