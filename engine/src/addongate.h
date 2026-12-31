#pragma once
#include <atomic>

// 串行 HTTP 线程先占用收件名额，再投递。后台任务只在无预订时退出。
// 这样最后一次网络回调或计时器使插件停止时也能回收栈，不会漏掉并发请求。
class AddonGate {
    enum : unsigned { Sleeping, Active, Reserved };
    std::atomic<unsigned> state{Sleeping};
public:
    bool sleeping() const { return state.load() == Sleeping; }
    bool needTask(bool http) { return state.exchange(http ? Reserved : Active) == Sleeping; }
    void received() { state.store(Active); }
    void failed() { state.store(Sleeping); }
    bool retire() {
        unsigned expected = Active;
        return state.compare_exchange_strong(expected, Sleeping);
    }
};
