#pragma once
// 只供本目录的桌面像素对照测试使用，模拟 S3 图集分配。
#include <cstdlib>
#define heap_caps_malloc(size,caps) std::malloc(size)
#define ps_calloc std::calloc
