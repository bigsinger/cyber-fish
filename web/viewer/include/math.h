#pragma once
#define IMPORT(name) __attribute__((import_module("env"),import_name(name)))
extern "C" {
float sinf(float) IMPORT("sin");
float cosf(float) IMPORT("cos");
float fmodf(float,float) IMPORT("fmod");
}
inline float floorf(float x){return __builtin_floorf(x);}
inline float sqrtf(float x){return __builtin_sqrtf(x);}
inline float fabsf(float x){return __builtin_fabsf(x);}
inline int abs(int x){return __builtin_abs(x);}
