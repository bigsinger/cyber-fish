#pragma once
// 桌面替身从构建目录的独立 FSR 文件读取像素，模拟固件挂载后的只读指针。
#include <cassert>
#include <cstdio>
#include "packedart.h"
namespace packedArt {
static_assert(extraBytes==0,"unexpected extension atlas");
alignas(4) static uint8_t image[baseBytes+3];
const uint8_t *bytes=nullptr;
static void mountTestImage(){
    FILE *f=std::fopen("base.fsr","rb");
    assert(f&&std::fread(image,1,baseBytes,f)==baseBytes);
    assert(std::fgetc(f)==EOF&&!std::ferror(f));
    std::fclose(f);
    bytes=image;
}
}
