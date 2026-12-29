#pragma once

#include <float.h>
#include <limits.h>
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

struct Script {
    Script() = default;
    Script(const Script&) = delete;
    Script& operator=(const Script&) = delete;
    ~Script() { close(); }

    bool begin(const uint8_t *text, unsigned bytes) {
        close();
        if (!text || !bytes || bytes > 8192 || !plainText(text, bytes)) return false;
        if (bytes >= 3 && !memcmp(text, "\xef\xbb\xbf", 3)) {
            text += 3;
            bytes -= 3;
        }
        Request r = {this, text, bytes, {}, nullptr, -1};
        return submit(r);
    }

    bool run(int event, int x, int y, int tick, int *vars, int *cue=nullptr) {
        if (!vm || !vars || event < 0 || event > 10) return false;
        int next[12];
        memcpy(next, vars, sizeof next);
        Request r = {this, nullptr, 0, {event, x, y, tick}, next, -1};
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
    };

    static constexpr unsigned heapLimit = 96 * 1024;
    static constexpr unsigned step = 64;
    static constexpr unsigned instructionLimit = 16384;
    lua_State *vm = nullptr;
    size_t used = 0;
    int64_t deadline = 0;
    unsigned remaining = 0;
    uint64_t seed = 0;

    static int64_t microsNow() {
#ifdef ESP_PLATFORM
        return esp_timer_get_time();
#else
        using namespace std::chrono;
        return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
#endif
    }

    // 源码为 UTF-8。拒绝隐藏在注释、长字符串中的零字节和非法编码。
    static bool plainText(const uint8_t *p, unsigned n) {
        const uint8_t *end = p + n;
        while (p < end) {
            unsigned c = *p++;
            if (c < 128) {
                if ((c < 32 && (c < 9 || c > 13)) || c == 127) return false;
                continue;
            }
            if (c < 0xc2 || c > 0xf4) return false;
            int more = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
            if (end - p < more) return false;
            if ((c == 0xe0 && *p < 0xa0) || (c == 0xed && *p >= 0xa0) ||
                (c == 0xf0 && *p < 0x90) || (c == 0xf4 && *p >= 0x90)) return false;
            while (more--) if ((*p++ & 0xc0) != 0x80) return false;
        }
        return true;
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
        if (block) s.used = base + size;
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
        if (--s.remaining == 0 || microsNow() >= s.deadline) fail(L);
    }

    static int slot(lua_State *L) {
        int exact;
        lua_Integer i = lua_tointegerx(L, 1, &exact);
        if (!request(L).vars || lua_type(L, 1) != LUA_TNUMBER || !exact || i < 0 || i >= 12)
            return fail(L);
        return int(i);
    }

    static int readVar(lua_State *L) {
        int i = slot(L);
        lua_pushinteger(L, request(L).vars[i]);
        return 1;
    }

    static int writeVar(lua_State *L) {
        int i = slot(L);
        lua_Number v = lua_tonumber(L, 2);
        if (lua_type(L, 2) != LUA_TNUMBER || !(v >= -DBL_MAX && v <= DBL_MAX)) return fail(L);
        request(L).vars[i] = v <= 0 ? 0 : v >= 255 ? 255 : int(v);
        return 0;
    }

    static int randomBelow(lua_State *L) {
        int exact;
        lua_Integer limit = lua_tointegerx(L, 1, &exact);
        if (lua_type(L, 1) != LUA_TNUMBER || !exact || limit <= 0) return fail(L);
        uint64_t &v = request(L).script->seed;
        v ^= v << 13;
        v ^= v >> 7;
        v ^= v << 17;
        lua_pushinteger(L, lua_Integer(v % uint64_t(limit)));
        return 1;
    }

    static const char *source(lua_State *, void *data, size_t *bytes) {
        Request &r = *static_cast<Request*>(data);
        *bytes = r.bytes;
        r.bytes = 0;
        return *bytes ? reinterpret_cast<const char*>(r.text) : nullptr;
    }

    // 注册、解析、查询全局表也可能分配失败，全部放在宿主保护调用内。
    static int invoke(lua_State *L) {
        Request &r = request(L);
        if (r.text) {
            lua_register(L, "get", readVar);
            lua_register(L, "set", writeVar);
            lua_register(L, "rand", randomBelow);
            if (lua_load(L, source, &r, "=scene", "t") != LUA_OK) return lua_error(L);
            lua_call(L, 0, 0);
        }
        if (lua_getglobal(L, "on") != LUA_TFUNCTION || lua_iscfunction(L, -1)) return fail(L);
        if (r.vars) {
            for (int arg : r.args) lua_pushinteger(L, arg);
            lua_call(L, 4, 1);
            // 点击脚本可指定已完成的动作，只回传提示，不重复执行规则。
            if (r.args[0] == 10 && lua_isinteger(L, -1)) {
                lua_Integer n = lua_tointeger(L, -1);
                if (n >= 0 && n < 8) r.cue = int(n);
            }
            lua_pop(L, 1);
        }
        return 0;
    }

    bool execute(Request &r) {
        const int64_t start = microsNow();
        deadline = start + (r.text ? 100000 : 20000);
        remaining = instructionLimit / step;
        if (r.text) {
            seed = uint64_t(start) | 1;
            vm = lua_newstate(allocate, this);
            if (!vm) return false;
        }
        auto **current = static_cast<Request**>(lua_getextraspace(vm));
        *current = &r;
        lua_sethook(vm, guard, LUA_MASKCOUNT, step);
        lua_pushcfunction(vm, invoke);
        int status = lua_pcall(vm, 0, 0, 0);
        *current = nullptr;
        return status == LUA_OK && microsNow() < deadline;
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
