#pragma once

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Xtensa 的 C++ 头文件可能隐藏 C99 的长整型常量，Lua 据此判断 ABI。
#if defined(ESP_PLATFORM) && !defined(LLONG_MAX)
#define LLONG_MAX __LONG_LONG_MAX__
#define LLONG_MIN (-LLONG_MAX - 1LL)
#define ULLONG_MAX (2ULL * LLONG_MAX + 1ULL)
#endif

extern "C" {
#include "lua/lua.h"
}

#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#else
#include <chrono>
#endif

namespace scene3 {
// 系统时钟由主循环只读采样。脚本不读取设备配置，也不启动网络请求。
struct WallTime {
    int hour,minute,second,month,day,weekday,year;
    unsigned phase;
};
static WallTime wall={};

// 宿主在启动时绑定只读快照。脚本不获取设备指针，上传试运行不调用采样器。
struct SystemInfo {
    float fps=0,spiMs=0,renderMs=0,presentFps=0;
    unsigned freeDramKB=0,freePsramKB=0,brightness=100,spiHz=0;
    bool clockValid=false,brightnessSupported=false;
    const char *appId="";
};
static void (*systemSampler)(SystemInfo &) = nullptr;

// 宿主只在启动时绑定。语音任务须在回调返回前复制文本，禁止阻塞等待播放。
static bool (*voiceSay)(const char *, size_t) = nullptr;
static bool (*voiceReady)() = nullptr;

struct ScriptStats {
    unsigned usedBytes,peakBytes,lastUs,nextBudget;
    const char *error;
};

struct Script {
    Script() = default;
    Script(const Script&) = delete;
    Script& operator=(const Script&) = delete;
    ~Script() { close(); }

    ScriptStats stats() const {
        return {unsigned(used), peak, lastUs, nextBudget, error};
    }

    bool begin(const uint8_t *text, unsigned bytes) {
        close();
        peak = lastUs = 0;
        nextBudget = instructionLimit;
        error = "source";
        if (!text || !bytes || bytes > 8192 || !plainText(text, bytes)) return false;
        if (bytes >= 3 && !memcmp(text, "\xef\xbb\xbf", 3)) {
            text += 3;
            bytes -= 3;
        }
        Request r = {this, text, bytes, {}, nullptr, -1, 0, nullptr, false};
        return submit(r);
    }

    bool run(int event, int x, int y, int tick, int *vars, int *cue=nullptr, unsigned ms=0, const WallTime *clock=nullptr) {
        if (!vm || !vars || event < 0 || event > 10) return false;
        int next[12];
        memcpy(next, vars, sizeof next);
        Request r = {this, nullptr, 0, {event, x, y, tick}, next, -1, ms, clock, false};
        if (!submit(r)) return false;
        memcpy(vars, next, sizeof next);
        if (cue) *cue = r.cue;
        return true;
    }

    void close() {
        if (vm) lua_close(vm);
        vm = nullptr;
        used = 0;
    }

private:
    struct Request {
        Script *script;
        const uint8_t *text;
        unsigned bytes;
        int args[4];
        int *vars;
        int cue;
        unsigned ms;
        const WallTime *clock;
        bool voiceSubmitted;
    };

    static constexpr unsigned heapLimit = 96 * 1024;
    static constexpr unsigned step = 64;
    static constexpr unsigned instructionLimit = 16384;
    lua_State *vm = nullptr;
    size_t used = 0;
    int64_t deadline = 0;
    unsigned remaining = 0;
    uint64_t seed = 0;
    bool named = false;
    unsigned peak = 0, lastUs = 0, nextBudget = instructionLimit;
    const char *error = "none";

    static int64_t microsNow() {
#ifdef ESP_PLATFORM
        return esp_timer_get_time();
#else
        using namespace std::chrono;
        return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
#endif
    }

    // 源码为 UTF-8。拒绝隐藏在注释、长字符串中的零字节和非法编码。
    static bool plainText(const uint8_t *p, unsigned n, bool speech=false) {
        bool content = !speech;
        const uint8_t *end = p + n;
        while (p < end) {
            unsigned c = *p++;
            if (c < 128) {
                if ((c < 32 && (speech || c < 9 || c > 13)) || c == 127) return false;
                if (c > 32) content = true;
                continue;
            }
            if (c < 0xc2 || c > 0xf4) return false;
            int more = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
            if (end - p < more) return false;
            if ((c == 0xe0 && *p < 0xa0) || (c == 0xed && *p >= 0xa0) ||
                (c == 0xf0 && *p < 0x90) || (c == 0xf4 && *p >= 0x90)) return false;
            unsigned cp = c & (0x3f >> more);
            while (more--) {
                if ((*p & 0xc0) != 0x80) return false;
                cp = (cp << 6) | (*p++ & 63);
            }
            if (!speech) continue;
            // 不接受 C1 控制码、换行、双向控制和隐藏分隔符。纯空白不可播报。
            if (cp <= 0x9f || cp == 0xad || cp == 0x61c || cp == 0xfeff ||
                (cp >= 0x200b && cp <= 0x200f) || (cp >= 0x2028 && cp <= 0x202e) ||
                (cp >= 0x2060 && cp <= 0x206f)) return false;
            if (cp != 0xa0 && cp != 0x1680 && !(cp >= 0x2000 && cp <= 0x200a) &&
                cp != 0x202f && cp != 0x205f && cp != 0x3000) content = true;
        }
        return content;
    }

    static void *allocate(void *opaque, void *ptr, size_t oldSize, size_t size) {
        Script &s = *static_cast<Script*>(opaque);
        // 新分配时 Lua 传来的 oldSize 可能是类型编号。
        const size_t base = s.used - (ptr ? oldSize : 0);
        if (!size) {
#ifdef ESP_PLATFORM
            heap_caps_free(ptr);
#else
            free(ptr);
#endif
            s.used = base;
            return nullptr;
        }
        if (size > heapLimit - base || microsNow() >= s.deadline) return nullptr;
#ifdef ESP_PLATFORM
        void *block = heap_caps_realloc(ptr, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
        void *block = realloc(ptr, size);
#endif
        if (block) {
            s.used = base + size;
            if (s.used > s.peak) s.peak = unsigned(s.used);
        }
        return block;
    }

    static Request &request(lua_State *L) {
        return **static_cast<Request**>(lua_getextraspace(L));
    }

    static int fail(lua_State *L) {
        lua_pushnil(L);
        return lua_error(L);
    }

    static void guard(lua_State *L, lua_Debug *) {
        Script &s = *request(L).script;
        if (--s.remaining == 0) {
            s.error = "instructions";
            fail(L);
        }
        if (microsNow() >= s.deadline) fail(L);
    }

    static int slot(lua_State *L) {
        if (!request(L).vars) return fail(L);
        return int(whole(L, 1, 0, 11));
    }

    static int localTime(lua_State *L) {
        const WallTime *a=request(L).clock;
        if (!a || !a->year) { lua_pushnil(L); return 1; }
        lua_pushinteger(L,a->hour);lua_pushinteger(L,a->minute);lua_pushinteger(L,a->second);
        lua_pushinteger(L,a->month);lua_pushinteger(L,a->day);lua_pushinteger(L,a->weekday);
        lua_pushinteger(L,a->year);return 7;
    }
    static int elapsedMs(lua_State *L) {
        lua_pushinteger(L,request(L).ms);return 1;
    }

    static int readVar(lua_State *L) {
        int i = slot(L);
        lua_pushinteger(L, request(L).vars[i]);
        return 1;
    }

    static int byteValue(lua_Number v) {
        return v <= 0 ? 0 : v >= 255 ? 255 : int(v);
    }

    static int writeVar(lua_State *L) {
        int i = slot(L);
        request(L).vars[i] = byteValue(number(L, 2));
        return 0;
    }

    static lua_Integer drawBelow(lua_State *L, lua_Integer limit) {
        uint64_t &v = request(L).script->seed;
        v ^= v << 13;
        v ^= v >> 7;
        v ^= v << 17;
        return lua_Integer(v % uint64_t(limit));
    }

    static int randomBelow(lua_State *L) {
        return pushInt(L, drawBelow(L, whole(L, 1, 1, LUA_MAXINTEGER)));
    }

#include "sceneluaapi.h"

    static const char *source(lua_State *, void *data, size_t *bytes) {
        Request &r = *static_cast<Request*>(data);
        *bytes = r.bytes;
        r.bytes = 0;
        return *bytes ? reinterpret_cast<const char*>(r.text) : nullptr;
    }

    // 已有 on 的包只走原入口，允许它们自由使用 on_tick 等全局名字。
    static const char *callback(int event) {
        switch (event) {
        case 8: return "on_tick";
        case 9: return "on_enter";
        case 10: return "on_tap";
        default: return "on_action";
        }
    }

    static bool handler(lua_State *L, const char *name) {
        const int type = lua_getglobal(L, name);
        if (type == LUA_TNIL) {
            lua_pop(L, 1);
            return false;
        }
        if (type != LUA_TFUNCTION || lua_iscfunction(L, -1)) fail(L);
        return true; // 供调用方执行或弹出
    }

    static int validateCallbacks(lua_State *L, Script &s) {
        s.named = !handler(L, "on");
        if (!s.named) {
            lua_pop(L, 1);
            return 0;
        }
        bool found = false;
        for (int i = 7; i <= 10; ++i) {
            if (handler(L, callback(i))) {
                lua_pop(L, 1);
                found = true;
            }
        }
        return found ? 0 : fail(L);
    }

    // 注册、解析、查询全局表也可能分配失败，全部放在宿主保护调用内。
    static int invoke(lua_State *L) {
        Request &r = request(L);
        if (r.text) {
            lua_register(L, "get", readVar);
            lua_register(L, "set", writeVar);
            lua_register(L, "rand", randomBelow);
            lua_register(L, "walltime", localTime);
            lua_register(L, "elapsed_ms", elapsedMs);
            registerScene(L);
            const int loadStatus = lua_load(L, source, &r, "=scene", "t");
            if (loadStatus != LUA_OK) {
                r.script->error = loadStatus == LUA_ERRMEM ? "memory" : "syntax";
                return lua_error(L);
            }
            lua_call(L, 0, 0);
            r.script->error = "callback";
            return validateCallbacks(L, *r.script);
        }
        const int e = r.args[0];
        int first = 0;
        if (r.script->named) {
            if (!handler(L, callback(e))) return 0;
            // 分别传入 tick、空参数、x/y/tick、动作编号/x/y/tick。
            first = e == 8 ? 3 : e == 9 ? 4 : e == 10 ? 1 : 0;
        } else if (!handler(L, "on")) return fail(L);
        for (int i = first; i < 4; ++i) lua_pushinteger(L, r.args[i]);
        // 无对应入口的事件不消耗预约。回调内设置的预算留给下一次。
        r.script->nextBudget = instructionLimit;
        lua_call(L, 4 - first, 1);
        // 点击脚本可指定已完成的动作，只回传提示，不重复执行规则。
        if (e == 10 && lua_isinteger(L, -1)) {
            lua_Integer n = lua_tointeger(L, -1);
            if (n >= 0 && n < 8) r.cue = int(n);
        }
        lua_pop(L, 1);
        return 0;
    }

    bool execute(Request &r) {
        const int64_t start = microsNow();
        deadline = start + (r.text ? 100000 : 20000);
        remaining = (r.text ? instructionLimit : nextBudget) / step;
        error = "runtime";
        if (r.text) {
            seed = uint64_t(start) | 1;
            vm = lua_newstate(allocate, this);
            if (!vm) {
                error = microsNow() >= deadline ? "timeout" : "memory";
                return false;
            }
        }
        auto **current = static_cast<Request**>(lua_getextraspace(vm));
        *current = &r;
        lua_sethook(vm, guard, LUA_MASKCOUNT, step);
        lua_pushcfunction(vm, invoke);
        int status = lua_pcall(vm, 0, 0, 0);
        *current = nullptr;
        const int64_t end = microsNow();
        if (!r.text) lastUs = unsigned(end - start);
        if (end >= deadline) error = "timeout";
        else if (status == LUA_ERRMEM) error = "memory";
        else if (status == LUA_OK) {
            error = "none";
            return true;
        }
        return false;
    }

#ifdef ESP_PLATFORM
    // 主循环串行提交上传检查和事件。两者共享一个按需启动的任务，
    // 避免嵌套表达式消耗主循环栈，也避免每秒重新申请任务栈。
    struct Worker {
        TaskHandle_t task;
        SemaphoreHandle_t done;
        Request *job;
        bool ok;

        static void loop(void *arg) {
            Worker &w = *static_cast<Worker*>(arg);
            for (;;) {
                ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
                w.ok = w.job->script->execute(*w.job);
                xSemaphoreGive(w.done);
            }
        }

        bool process(Request &r) {
            if (!task) {
                done = xSemaphoreCreateBinary();
                if (!done) return false;
                if (xTaskCreatePinnedToCore(loop, "scene-lua", 12 * 1024, this,
                                            1, &task, xPortGetCoreID()) != pdPASS) {
                    vSemaphoreDelete(done);
                    task = nullptr;
                    return false;
                }
            }
            job = &r;
            xTaskNotifyGive(task);
            xSemaphoreTake(done, portMAX_DELAY);
            job = nullptr;
            return ok;
        }
    };
#endif

    bool submit(Request &r) {
        error = "worker";
#ifdef ESP_PLATFORM
        static Worker worker = {};
        bool ok = worker.process(r);
#else
        bool ok = execute(r);
#endif
        if (!ok) close();
        return ok;
    }
};

inline bool checkScript(const uint8_t *text, unsigned bytes) {
    Script trial;
    return trial.begin(text, bytes);
}

} // namespace scene3
