#pragma once
// 在 boxgame 命名空间包含。只由动画任务同步调用，网络只读取打包后的状态。
namespace nightsky { static float entered; }
static playabi::Trail trails[28];
namespace modules {
static uint32_t *code;
static uint8_t *locals;
static unsigned capacity,localBytes,loaded=255;
static playabi::Entry entry;
static playabi::State vars;
static unsigned failure;
static unsigned revision;

static void release(){
#ifdef CYBER_FISH_ABI
    fishhost::install(0);
#endif
    entry=nullptr;loaded=255;
    if(code)heap_caps_free(code);
    if(locals)heap_caps_free(locals);
    code=nullptr;locals=nullptr;capacity=localBytes=0;
}
static void syncStar(){
    vars.star=data.star;vars.starAt=starAt;vars.quiz=quiz;
}
static void selectFigure(int id){
    if(id<0)skyNext();else skySelect(unsigned(id));
    syncStar();
}
static playabi::Figure figure(unsigned id){
    const auto &v=skyFigures[id<SkySet::size?id:0];
    return {v.dots+0,v.paths,v.count};
}
static unsigned burst(int op,int x,int y,int card){
    if(op>=0){
        unsigned ms=feature.play(op,t(),view().mask,x,y);
        showAction=op;showEnd=feature.end;
        return ms;
    }
    unsigned ms=feature.pattern(unsigned(card),t(),x,y);
    vars.op=feature.op; // 仅供模块本次调度选择触发器
    return ms;
}
static void display(int flags){drawStage(feature,t(),flags&1,flags&2,flags&4,view().style,true);}
static const playabi::Host services={
    sinf,cosf,sqrtf,floorf,fmodf,rnd,sprite,change,
    [](int op,unsigned ms){packages::trigger(op,ms);},
    selectFigure,[](int i,int y,int style){drawSkyCaption(unsigned(i),y,style);},
    figure,burst,display,
    [](void *p,const void *q,unsigned n){return memcpy(p,q,n);},
    [](void *p,int v,unsigned n){return memset(p,v,n);}
};

static bool prepare(unsigned slot){
    using namespace packages;
    failure=0;
    if(!has(slot)||db->items[slot].mode==Scene
#ifndef CYBER_FISH_ABI
       ||!db->items[slot].mode
#endif
    ){
        release();return true;
    }
    unsigned id=db->items[slot].mode;
    // 新包自包含。旧自定义副本可以共用该模式已安装的官方模块。
    unsigned provider=db->items[slot].play.bytes?slot:id;
    if(!has(provider)||!db->items[provider].play.bytes){failure=1;return false;}
    if(entry&&provider==loaded&&revision==db->disk.serial)return true;
    auto file=db->items[provider].play;
    auto *raw=db->load(provider,file);
    if(!raw){failure=2;return false;}
    playabi::Header h;
    if(!playabi::authenticate(raw,file.bytes,id,h)){free(raw);failure=3;return false;}
    // 代码只允许访问自己数据段的相对字面量。写 IRAM 之前逐项检查整张表。
    auto *body=sceneStorage::decode(raw+sizeof(h),h.packed,h.text+h.data+4*h.count,true);
    free(raw);raw=body;
    if(!raw){failure=7;return false;}
    auto *text=(uint32_t*)raw;
    auto *offsets=(const uint32_t*)(raw+h.text+h.data);
    for(unsigned i=0;i<h.count;++i){
        const unsigned pos=offsets[i];
        if(pos>=h.text||(pos&3)||(i&&pos<=offsets[i-1])||text[pos/4]-0x3d000000u>=h.total){
            free(raw);failure=4;return false;
        }
    }
    auto *memory=(uint8_t*)heap_caps_calloc(1,h.total,MALLOC_CAP_8BIT|MALLOC_CAP_INTERNAL);
    if(!memory){free(raw);failure=5;return false;}
    memcpy(memory,raw+h.text,h.data);
    for(unsigned i=0;i<h.count;++i){
        auto &p=text[offsets[i]/4];p=uint32_t(uintptr_t(memory))+(p-0x3d000000u);
    }
    auto *next=capacity>=h.text?code:(uint32_t*)heap_caps_malloc(h.text+16,MALLOC_CAP_EXEC|MALLOC_CAP_INTERNAL);
    if(!next){free(raw);heap_caps_free(memory);failure=6;return false;}
#ifdef CYBER_FISH_ABI
    fishhost::install(0);
#endif
    // 到这里才替换已运行的模块。确保对指令 RAM 只做对齐的 32 位访问。
    volatile uint32_t *dst=next;
    for(unsigned i=0;i<h.text/4;++i)dst[i]=text[i];
    for(unsigned i=h.text/4;i<h.text/4+4;++i)dst[i]=0;
    asm volatile("memw; isync" ::: "memory");
    free(raw);
    if(code!=next){if(code)heap_caps_free(code);code=next;capacity=h.text;}
    if(locals)heap_caps_free(locals);
    locals=memory;localBytes=h.total;
    loaded=provider;revision=db->disk.serial;
    entry=reinterpret_cast<playabi::Entry>(code+h.entry/4);
#ifdef CYBER_FISH_ABI
    if(!id)fishhost::install(reinterpret_cast<uintptr_t>(entry));
#endif
    return true;
}
static int call(int event,int a,int b,float dt){
    if(!entry||!data.mode)return -1;
    const int m=data.mode;
    auto &s=vars;
    auto &g=view();
    s.pixels=canvas;s.choice={g.mask,g.bg,g.style,g.extra,0x71};
    s.colors=elementink::active;
    s.now=t();s.effect=effectAt[m];s.next=nextAuto[m];s.op=action[m];
    s.x=aimX[m];s.y=aimY[m];s.target=focus[m];
    s.autoPlay=pond::autoPlay;s.hasPlan=packages::policy()!=nullptr;
    s.delay=packages::interval(m==Space?12.f:1.1f);
    s.automatic=packages::pool(0xff);s.decor=hasDecor()||burstActive;
    s.busy=packages::remaining(millis())>0;
    s.pats=data.pats[0];
    if(m==Farm){
        static_assert(sizeof(s.plots)==sizeof(data.plots),"plot ABI");
        s.harvest=data.harvest;s.rain=rainUntil;
        memcpy(s.water,water,sizeof(water));memcpy(s.plots,data.plots,sizeof(data.plots));
    }
    if(m==Space){
        syncStar();s.glowUntil=glowUntil;s.meteorAt=meteorAt;
        for(int k=0;k<3;k++)s.positions[k]=widgets::on(k)?widgets::config.pos[k]:255;
        auto set=skySet(current);memcpy(s.sky,set.bits,sizeof s.sky);
        memcpy(s.trails,trails,sizeof trails);
    }
    int result=entry(&services,&s,event,a,b,dt);
    nextAuto[m]=s.next;
    if(m==Pets)data.pats[0]=s.pats;
    if(m==Farm){
        data.harvest=s.harvest;rainUntil=s.rain;
        memcpy(water,s.water,sizeof(water));memcpy(data.plots,s.plots,sizeof(data.plots));
    }
    if(m==Space){
        data.star=s.star;starAt=s.starAt;quiz=s.quiz;glowUntil=s.glowUntil;
        meteorAt=s.meteorAt;nightsky::entered=s.entered;
        memcpy(trails,s.trails,sizeof trails);
    }
    return result;
}
} // modules
