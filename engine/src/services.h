#pragma once
#include <atomic>
#include <esp_spi_flash.h>
#include <esp_http_server.h>
#include "servicebank.h"
#define CYBERBOX_PLUGIN_METER 1
#include "pluginmeter.h"

namespace boxRadio {
static void init(Preferences&,bool);
static void tick(uint32_t,bool,bool,bool);
static void stop();
static bool idle();
static bool busy();
static bool preset(unsigned,unsigned);
static esp_err_t http(httpd_req_t*);
}

namespace boxCalendar {
static bool init(bool);
static bool tick(uint32_t);
static bool alarm(unsigned,uint32_t,uint32_t,const char *,const uint32_t *);
static esp_err_t http(httpd_req_t*);
static void overlay(uint16_t*);
}
namespace boxPresence {
static bool init(Preferences&,bool);
static void tick(uint32_t,bool);
static esp_err_t http(httpd_req_t*);
static void overlay(uint16_t*);
}
namespace services {
static const char *const ids[servicebank::slots]={"voice","radio","calendar","presence"};
static const char *const names[servicebank::slots]={"智能语音","网络电台","日期时间","Wi-Fi 探人"};
static unsigned lookup(const char *key){
    for(unsigned i=0;i<servicebank::slots;i++)if(!strcmp(key,ids[i]))return i;
    return servicebank::slots;
}
// 链接完再由 linkservices.py 写入与程序、插件符号布局匹配的构建指纹。
static const uint8_t binding[] __attribute__((used))={
    'C','y','b','e','r','B','o','x','4','A','p','i',':',
    0x80,0x81,0x82,0x83,0x84,0x85,0x86,0x87,0x88,0x89,0x8a,0x8b,0x8c,0x8d,0x8e,0x8f,
    0x90,0x91,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0x9b,0x9c,0x9d,0x9e,0x9f
};
static servicebank::Bank bank;
static std::atomic<bool> on[servicebank::slots];
// 保留四个固定映射，空槽禁止调用。最后一个工作线程在宿主内核内交还执行权，随后才能擦写 XIP。
static std::atomic<unsigned> tasks[servicebank::slots];
static std::atomic<bool> closing{false};
// 只累计主循环进插件的次数和耗时。单独报告后台任务数，不把调用耗时标成整机 CPU 负载。
struct Activity {
    std::atomic<unsigned> ticks{0},elapsed{0};
};
static Activity activity[servicebank::slots];
struct Tick:meter::Scope {
    unsigned id,start;
    explicit Tick(unsigned i):meter::Scope(i),id(i),start(micros()){}
    ~Tick(){
        activity[id].elapsed.fetch_add(micros()-start);
        activity[id].ticks.fetch_add(1);
    }
};
static __attribute__((noinline,noclone,noreturn)) void departed(unsigned id){
    tasks[id].fetch_sub(1);
    vTaskDelete(nullptr);
    for(;;)vTaskDelay(portMAX_DELAY);
}
static std::atomic<int> change{0};
static bool mapped[servicebank::slots]={},available=false;
static uint32_t mapError=0;
static spi_flash_mmap_handle_t handles[servicebank::slots]={};
// S3 共用指令/数据 MMU。只在启动早期有序占用虚地址，确认页号后立即退还前缀占位映射。
// 不改 MMU 表，不使用可写 RAM 执行代码。主区必须先通过签名、目标、构建和读回校验。
static bool reserve(){
    constexpr uintptr_t base=0x42000000,first=0x630000,last=0x770000;
    const void *ptr=nullptr;
    spi_flash_mmap_handle_t pad=0;
    auto rc=spi_flash_mmap(first,last-first,SPI_FLASH_MMAP_INST,&ptr,&pad);
    if(rc!=ESP_OK){mapError=rc;return false;}
    uintptr_t start=uintptr_t(ptr)-base;
    spi_flash_munmap(pad);
    if(start>first){mapError=uintptr_t(ptr);return false;}
    // 用无关页填充前缀，防止重复映射到应用或已安装资源的同一页。
    if(start<first){
        int pages[first>>16];
        unsigned n=(first-start)>>16;
        for(unsigned i=0;i<n;i++)pages[i]=0xaf;
        rc=spi_flash_mmap_pages(pages,n,SPI_FLASH_MMAP_INST,&ptr,&pad);
        if(rc!=ESP_OK){mapError=rc;return false;}
        if(uintptr_t(ptr)!=base+start){mapError=uintptr_t(ptr);spi_flash_munmap(pad);return false;}
    }
    for(unsigned id=0;id<servicebank::slots;id++){
        uint32_t off=servicebank::address(id),length=servicebank::capacity(id);
        rc=spi_flash_mmap(off,length,SPI_FLASH_MMAP_INST,&ptr,&handles[id]);
        if(rc!=ESP_OK){mapError=rc;break;}
        mapped[id]=true;
        if(uintptr_t(ptr)!=base+off){mapError=uintptr_t(ptr);break;}
        for(unsigned pos=off;pos<off+length;pos+=65536){
            if(spi_flash_cache2phys((const void*)(0x3c000000+pos))!=pos||
               spi_flash_cache2phys((const void*)(base+pos))!=pos){mapError=pos;break;}
        }
        if(mapError)break;
    }
    if(start<first)spi_flash_munmap(pad);
    for(unsigned id=0;id<servicebank::slots;id++)if(mapped[id]&&mapError){
        spi_flash_munmap(handles[id]);mapped[id]=false;
    }
    return !mapError;
}
static void mount(){
    uint8_t id[32];
    auto *p=reinterpret_cast<const volatile uint8_t*>(binding+13);
    for(unsigned n=0;n<32;n++)id[n]=p[n];
    available=bank.mount(id)&&reserve();
    Serial.printf("CB4 XIP %x bank %u voice %d radio %d\n",mapError,bank.serial(),mapped[0],mapped[1]);
}
static void begin();
static void poll();
static bool voice(){return on[0].load();}
static bool radio(){return on[1].load();}
static bool dates(){return on[2].load();}
static bool presence(){return on[3].load();}
static bool enabled(unsigned id){return on[id].load();}
}
