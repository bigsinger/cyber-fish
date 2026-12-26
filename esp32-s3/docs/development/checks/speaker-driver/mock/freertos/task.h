#pragma once
#include <assert.h>
#include <setjmp.h>

// 测试用单线程调度。任务等到没有通知时退回检查点，避免真实等待。
using TaskHandle_t=void(*)(void*);
using portMUX_TYPE=int;
enum { pdTRUE=1,pdPASS=1,portMAX_DELAY=-1,portMUX_INITIALIZER_UNLOCKED=0,tskIDLE_PRIORITY=0 };
static TaskHandle_t workerTask;
static jmp_buf idle;
static bool pending,denyTask;
static void portENTER_CRITICAL(portMUX_TYPE *m){assert(!*m);*m=1;}
static void portEXIT_CRITICAL(portMUX_TYPE *m){assert(*m);*m=0;}
static int pdMS_TO_TICKS(int ms){return ms;}
static int xTaskCreatePinnedToCore(TaskHandle_t entry,const char*,int,void*,int priority,TaskHandle_t *task,int core){
    assert(core==0&&!workerTask&&priority>6);
    if(denyTask)return 0;
    workerTask=*task=entry;
    return pdPASS;
}
static void xTaskNotifyGive(TaskHandle_t t){assert(t==workerTask);pending=true;}
static void ulTaskNotifyTake(int,int){
    if(!pending)longjmp(idle,1);
    pending=false;
}
