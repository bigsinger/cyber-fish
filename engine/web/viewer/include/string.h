#pragma once
#include <stddef.h>
#define memcpy __builtin_memcpy
#define memset __builtin_memset
#define memmove __builtin_memmove
inline size_t strlen(const char *s){size_t n=0;while(s[n])++n;return n;}
