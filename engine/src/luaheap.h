#pragma once
#include <stdlib.h>
#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#endif

// 两类沙箱共用 Lua 分配契约，但每个实例独占配额、统计和生命周期。
// 保持平凡结构，既可作为场景成员，也可随后台插件由 ps_calloc 分配。
struct LuaHeap {
    unsigned used, peak;

    void *resize(void *ptr, size_t oldSize, size_t size, unsigned limit) {
        // 新对象传入的 oldSize 可能是 Lua 类型标记。失败时原块仍归虚拟机。
        if (ptr && oldSize > used) return nullptr;
        const size_t base = used - (ptr ? oldSize : 0);
        if (!size) {
#ifdef ESP_PLATFORM
            heap_caps_free(ptr);
#else
            free(ptr);
#endif
            used = unsigned(base);
            return nullptr;
        }
        if (base > limit || size > limit - base) return nullptr;
#ifdef ESP_PLATFORM
        void *block = heap_caps_realloc(ptr, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
        void *block = realloc(ptr, size);
#endif
        if (block) {
            used = unsigned(base + size);
            if (used > peak) peak = used;
        }
        return block;
    }
};
