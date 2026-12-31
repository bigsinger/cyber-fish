#include <cassert>
#include <stdint.h>
#include "../../src/luaheap.h"
#include "../../src/addongate.h"

int main() {
    LuaHeap a{}, b{};
    auto *p = static_cast<char*>(a.resize(nullptr, 8, 96, 96));
    auto *q = b.resize(nullptr, 7, 64, 64);
    assert(p && q && a.used == 96 && b.used == 64);
    *p = 42;
    // 分配失败不可破坏已有内容、峰值、额度或其他 VM。
    assert(!a.resize(nullptr, 8, 1, 96));
    assert(!a.resize(p, 96, SIZE_MAX, 96));
    assert(!a.resize(p, 97, 1, 96));
    assert(*p == 42 && a.used == 96 && a.peak == 96);
    p = static_cast<char*>(a.resize(p, 96, 32, 96));
    assert(p && *p == 42 && a.used == 32 && a.peak == 96 && b.used == 64);
    assert(!a.resize(p, 32, 0, 96) && !a.used);
    assert(!b.resize(q, 64, 0, 64) && !b.used && b.peak == 64);

    AddonGate g;
    assert(g.sleeping() && g.needTask(true));
    g.failed();
    assert(g.sleeping() && g.needTask(false));
    // 自动启动失败时退出。若网络回复到达后 HTTP 抢先预订，不得丢请求。
    assert(g.retire() && g.needTask(true));
    assert(!g.retire());
    g.received();
    assert(!g.needTask(true) && !g.retire());
    g.received();
    assert(g.retire() && g.sleeping());
    // 任务先退出，随后的 HTTP 请求应当唤起一个新任务。
    assert(g.needTask(true) && !g.sleeping());
    g.received();
    assert(g.retire() && !g.retire());
}
