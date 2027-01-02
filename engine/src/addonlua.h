#pragma once
#include "luaheap.h"
// 只开放白名单 API。不挂载 Lua 标准库、文件系统、字节码加载器和主循环对象。
namespace addons {
constexpr unsigned slots=packages::pluginSlots;
enum Op:uint8_t {Show,Play,Tune,Silence};
struct Action {unsigned slot,epoch;Op op;int a,b;uint32_t time;};
static QueueHandle_t actions;
static bool postSpeech(unsigned,unsigned,const char *);
static std::atomic<unsigned> epochs[slots],themeIndex{0};
static std::atomic<bool> suspended{false};
static bool requestNet(unsigned slot,unsigned epoch,const char *url);
struct Runtime {
    Meta *meta;Zip archive;
    lua_State *vm;
    LuaHeap heap;
    unsigned slot,epoch,lastUs,fuel;
    unsigned origin,budget,spent,checkAt;
    const char *event,*key,*payload,*problem;
    bool testing,closing;
    char status[193],url[321];
    uint32_t due,period,lastHttp;
    char spoken[181]{};
    Action out[3];unsigned count;
    static Runtime &self(lua_State *L){return **static_cast<Runtime**>(lua_getextraspace(L));}
    static int fail(lua_State *L){lua_pushnil(L);return lua_error(L);}
    static void allow(lua_State *L,unsigned bit){
        if(!(self(L).meta->perms&bit))fail(L);
    }
    static const char *arg(lua_State *L,int i,size_t maxLen){
        size_t n=0;const char *s=lua_tolstring(L,i,&n);
        if(!s||n!=strlen(s)||!text(s,maxLen))fail(L);
        return s;
    }
    static int num(lua_State *L,int i,int low,int high){
        if(!lua_isinteger(L,i))return fail(L);
        auto v=lua_tointeger(L,i);
        return (v<low||v>high)?fail(L):int(v);
    }
    static void *allocate(void *ctx,void *ptr,size_t old,size_t bytes){
        return static_cast<Runtime*>(ctx)->heap.resize(ptr,old,bytes,64*1024);
    }
    unsigned elapsed()const{
        int32_t us=int32_t(servicebank::io::executionClock()-origin);
        return us>0?unsigned(us):0;
    }
    static void step(lua_State *L,lua_Debug *){
        auto &r=self(L);
        // 主动执行的 64 条指令按段计时，避免一次 Wi-Fi / NVS 抢占让正常服务被隔离。
        // 另有独立硬上限，极慢的宿主调用也不能长时间阻塞同队列的其他服务。
        unsigned at=r.elapsed(),delta=at-r.checkAt;
        r.checkAt=at;
        r.spent+=delta>2000?2000:delta;
        if(!(--r.fuel)||r.spent>r.budget||at>750000){
            r.problem=!r.fuel?"脚本超出指令预算，已停用":"脚本超出分段时间预算，已停用";
            fail(L);
        }
    }
    static int get(lua_State *L){
        allow(L,Settings);
        auto *c=self(L).meta->lookup(arg(L,1,24));
        if(!c||c->kind==Button)return fail(L);
        if(c->kind==Number)lua_pushinteger(L,atoi(c->value));
        else if(c->kind==Switch)lua_pushboolean(L,c->value[0]=='1');
        else lua_pushstring(L,c->value);
        return 1;
    }
    static int statusText(lua_State *L){
        size_t n=0;const char *s=lua_tolstring(L,1,&n);
        if(!s||n>192||strlen(s)!=n||!text(s,192,true))return fail(L);
        memcpy(self(L).status,s,n+1);return 0;
    }
    // 复用系统已有的只读诊断值。仅按脚本请求取一次，宿主不轮询、不缓存。
    static int systemInfo(lua_State *L){
        allow(L,SystemRead);
        const char *key=arg(L,1,16);
        if(!strcmp(key,"heap"))lua_pushinteger(L,ESP.getFreeHeap());
        else if(!strcmp(key,"psram"))lua_pushinteger(L,ESP.getFreePsram());
        else if(!strcmp(key,"rssi")){
            int value=WiFi.status()==WL_CONNECTED?WiFi.RSSI():0;
            if(value<0&&value>-120)lua_pushinteger(L,value);else lua_pushnil(L);
        }else return fail(L);
        return 1;
    }
    static int timer(lua_State *L){
        allow(L,Timer);auto &r=self(L);
        unsigned v=num(L,1,0,86400000);
        if(v&&v<250)return fail(L);
        r.period=lua_toboolean(L,2)?v:0;
        r.due=v?(millis()+v)|1u:0;
        return 0;
    }
    static int now(lua_State *L){lua_pushinteger(L,millis());return 1;}
    static int clock(lua_State *L){
        time_t t=time(nullptr)+widgets::config.offset*60;struct tm local={};
        if(t<1609459200||!gmtime_r(&t,&local))return 0;
        lua_pushinteger(L,local.tm_hour);lua_pushinteger(L,local.tm_min);lua_pushinteger(L,local.tm_sec);
        lua_pushinteger(L,local.tm_wday);lua_pushinteger(L,local.tm_year+1900);
        lua_pushinteger(L,local.tm_mon+1);lua_pushinteger(L,local.tm_mday);return 7;
    }
    static int theme(lua_State *L){
        allow(L,Theme);lua_pushinteger(L,themeIndex.load());return 1;
    }
    static int asset(lua_State *L){
        auto path=arg(L,1,64);
        auto f=self(L).archive.find(path);
        if(!f||strncmp(path,"assets/",7))return 0;
        unsigned start=lua_isnoneornil(L,2)?0:num(L,2,0,f->bytes);
        unsigned len=lua_isnoneornil(L,3)?4096:num(L,3,1,4096);
        if(len>f->bytes-start)len=f->bytes-start;
        lua_pushlstring(L,(const char*)f->data+start,len);
        lua_pushinteger(L,f->bytes);return 2;
    }
    static int effect(lua_State *L,Op op,int a,int b){
        auto &r=self(L);bool ok=r.count<3&&!suspended.load()&&!r.closing;
        if(ok)r.out[r.count++]={r.slot,r.epoch,op,a,b,millis()};
        lua_pushboolean(L,ok);return 1;
    }
    static int speak(lua_State *L){
        allow(L,Speech);auto &r=self(L);
        auto *s=arg(L,1,180);
        bool ok=*s&&!r.spoken[0]&&!r.closing&&!suspended.load()&&speechBridge::available()&&!speechBridge::busy();
        if(ok)strcpy(r.spoken,s);
        lua_pushboolean(L,ok);return 1;
    }
    static int show(lua_State *L){
        allow(L,Message);return effect(L,Show,num(L,1,0,notes::groups-1),lua_isnoneornil(L,2)?-1:num(L,2,0,63));
    }
    static int play(lua_State *L){allow(L,Sound);return effect(L,Play,num(L,1,0,boxSound::count-1),0);}
    static int tune(lua_State *L){
        allow(L,Radio);return effect(L,Tune,num(L,1,0,INT32_MAX),num(L,2,1,1440));
    }
    static int silence(lua_State *L){allow(L,Radio);return effect(L,Silence,0,0);}
    static int fetch(lua_State *L){
        allow(L,Http);auto &r=self(L);auto s=arg(L,1,320);
        if(strncmp(s,"https://",8)||strpbrk(s,"\\#@ \t"))return fail(L);
        const char *a=s+8;auto len=strcspn(a,"/");
        bool valid=false;
        for(auto &h:r.meta->hosts)if(len&&strlen(h)==len&&!memcmp(a,h,len))valid=true;
        if(!valid)return fail(L);
        bool ok=!r.url[0]&&!r.closing&&(!r.lastHttp||millis()-r.lastHttp>=30000);
        if(ok)strcpy(r.url,s);
        lua_pushboolean(L,ok);return 1;
    }
    static int value(lua_State *L){
        // 允许在受限的 HTTP 回复或包内 JSON 中提取标量，绝不把回复作为代码执行。
        const char *k=arg(L,2,64);
        size_t n=0;auto s=lua_tolstring(L,1,&n);
        if(!s||n>4096)return fail(L);
        auto doc=parse(s,n);auto v=field(doc,k);
        char buf[257]={};int kind=0;double number=0;
        if(cJSON_IsString(v)&&text(v->valuestring,256)){strcpy(buf,v->valuestring);kind=1;}
        else if(cJSON_IsNumber(v)){kind=2;number=v->valuedouble;}
        else if(cJSON_IsBool(v)){kind=3;number=cJSON_IsTrue(v);}
        cJSON_Delete(doc);
        if(kind==1)lua_pushstring(L,buf);
        else if(kind==2)lua_pushnumber(L,number);
        else if(kind==3)lua_pushboolean(L,number!=0);
        else return 0;
        return 1;
    }
    static const char *reader(lua_State*,void *p,size_t *len){
        auto &s=*(const char**)p;
        auto chunk=s;*len=chunk?strlen(chunk):0;s=nullptr;return chunk;
    }
    static int invoke(lua_State *L){
        auto &r=self(L);
        if(!strcmp(r.event,"start")){
            struct Func{const char *name;lua_CFunction fn;};
            static const Func api[]={{"tts",speak},{"system",systemInfo},{"get",get},{"status",statusText},{"timer",timer},{"now",now},{"clock",clock},
              {"message",show},{"sound",play},{"radio",tune},{"stop_radio",silence},{"theme",theme},
              {"asset",asset},{"fetch",fetch},{"value",value}};
            lua_createtable(L,0,sizeof(api)/sizeof(*api));
            for(auto &a:api){lua_pushcfunction(L,a.fn);lua_setfield(L,-2,a.name);}
            lua_setglobal(L,"box");
            const char *code=r.archive.source("main.lua");
            if(lua_load(L,reader,&code,"=plugin","t")!=LUA_OK)return lua_error(L);
            lua_call(L,0,0);
        }
        if(lua_getglobal(L,"on_event")!=LUA_TFUNCTION||lua_iscfunction(L,-1))return fail(L);
        lua_pushstring(L,r.event);lua_pushstring(L,r.key);lua_pushstring(L,r.payload);
        lua_call(L,3,0);
        return 0;
    }
    bool call(const char *e,const char *k="",const char *v=""){
#ifdef CYBERBOX_PLUGIN_METER
        services::meter::Scope callback(services::meter::addon(slot));
#endif
        bool load=!vm;
        event=e;key=k;payload=v;count=0;url[0]=0;
        origin=servicebank::io::executionClock();spent=checkAt=0;
        budget=load?150000:30000;fuel=load?512:192;
        if(load){
            vm=lua_newstate(allocate,this);if(!vm)return false;
            *static_cast<Runtime**>(lua_getextraspace(vm))=this;
            lua_sethook(vm,step,LUA_MASKCOUNT,64);
        }
        lua_pushcfunction(vm,invoke);
        int rc=lua_pcall(vm,0,0,0);
        lastUs=elapsed();
        if(rc==LUA_ERRMEM)problem="脚本内存达到 64 KiB 上限，已停用";
        return rc==LUA_OK;
    }
    void flush(){
        if(testing||closing)return;
        if(spoken[0]){if(!postSpeech(slot,epoch,spoken))strcpy(status,"播报繁忙");spoken[0]=0;}
        for(unsigned i=0;i<count;i++)if(!xQueueSend(actions,out+i,0))strcpy(status,"操作队列繁忙");
        if(url[0]){
            if(requestNet(slot,epoch,url))lastHttp=millis()|1;
            else strcpy(status,"网络请求繁忙，请稍后再试");
        }
        count=0;url[0]=0;
    }
    void dispose(){
        if(vm)lua_close(vm);
        archive.clear();free(this);
    }
};
}
