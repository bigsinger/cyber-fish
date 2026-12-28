#pragma once
#include <assert.h>
#include <stddef.h>
#include <stdint.h>

// 只模拟驱动用到的调用，常量用于区分测试行为，不代表硬件寄存器。
using i2s_port_t=int;
using i2s_mode_t=int;
enum { ESP_OK=0, I2S_NUM_0=0, I2S_PIN_NO_CHANGE=-1, I2S_MODE_MASTER=1, I2S_MODE_TX=2,
       I2S_BITS_PER_SAMPLE_32BIT=32, I2S_CHANNEL_FMT_RIGHT_LEFT=3,
       I2S_COMM_FORMAT_STAND_I2S=4, ESP_INTR_FLAG_LEVEL1=1 };
struct i2s_config_t {
    int mode,sample_rate,bits_per_sample,channel_format,communication_format;
    int intr_alloc_flags,dma_buf_count,dma_buf_len;
    bool tx_desc_auto_clear;
};
struct i2s_pin_config_t { int mck_io_num,data_in_num,bck_io_num,ws_io_num,data_out_num; };
enum Fault { None,Install,Pins,Write,ShortWrite };
static Fault fault;
static unsigned installed,closed;
static int expectedRate=32000;
static int i2s_driver_install(int port,const i2s_config_t *c,int,void*){
    assert(port==I2S_NUM_0&&c->sample_rate==expectedRate&&c->bits_per_sample==32);
    assert(c->channel_format==I2S_CHANNEL_FMT_RIGHT_LEFT&&c->communication_format==I2S_COMM_FORMAT_STAND_I2S);
    assert(c->dma_buf_len==256&&c->dma_buf_count==6&&c->tx_desc_auto_clear);
    if(fault==Install)return -1;
    ++installed;
    return ESP_OK;
}
static int i2s_zero_dma_buffer(int){return ESP_OK;}
static int i2s_set_pin(int,const i2s_pin_config_t *p){
    assert(p->mck_io_num==-1&&p->data_in_num==-1);
    assert(p->bck_io_num==15&&p->ws_io_num==16&&p->data_out_num==7);
    return fault==Pins?-1:ESP_OK;
}
static int i2s_driver_uninstall(int){++closed;return ESP_OK;}
static int i2s_write(int,const void*,size_t,size_t*,int);

// 一个帧含两个有符号 32 位槽。左右必须相同，24 位有效样本左对齐。
static inline int sampleQ23(const void *data,unsigned frame){
    const auto *p=static_cast<const int32_t*>(data)+2*frame;
    assert(p[0]==p[1]&&(uint32_t(p[0])&255)==0);
    return p[0]/256;
}
