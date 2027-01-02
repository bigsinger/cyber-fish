#pragma once
#include <atomic>
namespace speechBridge {
static std::atomic<unsigned> mail{0};
static std::atomic<int> reply{0};
static char inbox[185];
static unsigned metric(unsigned);
static bool available();
static bool request(const char *text, bool alarm);
static int poll(); // 1 忙，0 完成，-1 失败，-2 手动中止
static void cancel();
static bool busy();
static void pump();
}
