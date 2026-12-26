#pragma once
#include <assert.h>
#include <stdint.h>

using gpio_num_t=int;
enum { GPIO_NUM_7=7, GPIO_NUM_15=15, GPIO_NUM_16=16, GPIO_MODE_DISABLE=0, GPIO_PULLDOWN_ENABLE=1 };
struct gpio_config_t { uint64_t pin_bit_mask; int mode,pull_down_en; };
static unsigned released;
static int gpio_config(const gpio_config_t *p){
    assert(p->pin_bit_mask==((1u<<7)|(1u<<15)|(1u<<16)));
    assert(p->mode==GPIO_MODE_DISABLE&&p->pull_down_en==GPIO_PULLDOWN_ENABLE);
    ++released;
    return 0;
}
