#pragma once
#include "boxversion.h"
#include <esp_spi_flash.h>

// 只有动画线程修改这些状态。网络线程只读取快照。
// 各玩法按需解码活动图片，不把四兆像素常驻在 PSRAM。
namespace boxgame {
constexpr uint32_t address=0xb00000,limit=0x400000;
constexpr int count=180;
struct Block {uint32_t offset,bytes;uint16_t w,h;};
struct Archive {uint32_t magic,size,crc,total;Block images[count];};
static_assert(sizeof(Archive)==2176,"CBX1 layout");
static const Archive *art;
static uint16_t *images[count];
static spi_flash_mmap_handle_t mapping;
inline bool mount(){
    uint32_t header[4],size=0;
    if(esp_flash_get_size(esp_flash_default_chip,&size)!=ESP_OK||size<address+limit||
       esp_flash_read(esp_flash_default_chip,header,address,16)!=ESP_OK||
       header[0]!=0x31584243||header[1]<sizeof(Archive)||header[1]>limit||
       header[2]!=BOX_CRC||header[3]!=count)return false;
    const void *p=nullptr;
    if(spi_flash_mmap(address,header[1],SPI_FLASH_MMAP_DATA,&p,&mapping)!=ESP_OK)return false;
    auto *a=static_cast<const Archive*>(p);
    bool ok=esp_rom_crc32_le(0,(const uint8_t*)p+16,a->size-16)==a->crc;
    uint32_t at=sizeof(Archive);
    for(const auto &b:a->images){
        if(!b.bytes)continue;
        if(!b.w||!b.h||b.w>W||b.h>H||b.offset!=at||b.bytes>a->size-at){ok=false;break;}
        at+=b.bytes;
    }
    if(!ok||at!=a->size){spi_flash_munmap(mapping);return false;}
    art=a;return true;
}
static uint32_t cached;
static uint16_t *picture(unsigned id){
    if(!art||id>=count)return nullptr;
    const Block &b=art->images[id];
    if(!images[id]&&b.bytes){
        auto *p=sceneStorage::decode((const uint8_t*)art+b.offset,b.bytes,b.w*b.h*2,true);
        if(p){images[id]=(uint16_t*)p;cached+=b.w*b.h*2;}
    }
    return images[id];
}
static void drop(unsigned id){
    if(images[id]){
        const Block &b=art->images[id];
        cached-=b.w*b.h*2;free(images[id]);images[id]=nullptr;
    }
}
static void clear(){for(int i=0;i<count;i++)drop(i);}
enum Mode {Fish,Fireworks,Farm,Cats,Dogs,Space};
constexpr unsigned sizes[]={0,9,6,6,8,24};
struct Prop {uint8_t k,x,y;};
struct Selection {
    uint32_t mask;
    uint8_t bg,style,extra,num;
    Prop props[3];
    uint8_t pad[3];
};
struct Plot {uint8_t crop,age;};
struct Save {
    uint16_t version;
    uint8_t mode,fest;
    Selection game[6];
    uint32_t pats[2],harvest;
    Plot plots[12];
    uint8_t star,pad[3];
};
static Save data,previous;
static bool writable,dirty,quiz;
static uint32_t saveAfter,starPool;
static float clockAt[6],nextAuto[6],effectAt[6],meteorAt,starAt,flashAt=-8,water[12],rainUntil,glowUntil;
static int action[6],focus[6],aimX[6],aimY[6],lit=-1;
static unsigned rnd(unsigned n){return n?esp_random()%n:0;}
static unsigned choices(unsigned i){return (1u<<sizes[i])-1;}
static Selection &view(){return data.game[data.mode];}
static float t(){return clockAt[data.mode];}
static int pick(uint32_t mask){
    if(!mask)return 0;
    unsigned n=rnd(__builtin_popcount(mask));
    while(n--)mask&=mask-1;
    return __builtin_ctz(mask);
}
static unsigned ripe(){
    unsigned n=0;for(auto &p:data.plots)n+=p.crop&&p.age>=100;return n;
}
static bool valid(const Save &v){
    if(v.version!=1||v.mode>Space||v.fest>5||v.star>=24||!(v.game[Space].mask&(1u<<v.star)))return false;
    for(int i=1;i<=Space;i++){
        const auto &g=v.game[i];
        if(!g.mask||g.mask>choices(i)||g.style>=3||g.bg>=(i==Space?1:6)||g.extra>1||g.num>3||(i==Space&&g.num))return false;
        for(int j=0;j<g.num;j++)if(g.props[j].k>=6||g.props[j].x>=W||g.props[j].y>=H)return false;
    }
    for(auto &p:v.plots)if(p.crop>6||p.age>100)return false;
    return true;
}
static void begin(Preferences &prefs,bool nvs){
    data.version=1;
    for(int i=1;i<=Space;i++){
        auto &g=data.game[i];g.extra=1;g.mask=choices(i);
        effectAt[i]=-100;action[i]=-1;nextAuto[i]=3;
    }
    data.game[1].style=1;data.game[1].mask=0x1cf; // 原先四种及银树、多级、锦冠
    data.game[3].mask=data.game[4].mask=7;
    data.star=12;
    for(int i=0;i<12;i++)data.plots[i]={uint8_t(1+i%6),uint8_t(i%4?15+i*6:100)};
    if(!mount()){Serial.println("CBX1 missing, aquarium only");return;}
    Save saved={};
    if(nvs&&!prefs.isKey("box1"))writable=true;
    else if(nvs&&prefs.getBytesLength("box1")==sizeof(saved)&&
       prefs.getBytes("box1",&saved,sizeof(saved))==sizeof(saved)&&valid(saved)){
        data=saved;writable=true;
    }
    previous=data;starAt=12;meteorAt=.75f;
}
static void change(){if(!dirty)saveAfter=millis()+2400;dirty=true;}
static bool persist(Preferences &p,uint32_t now){
    if(!dirty||int32_t(now-saveAfter)<0)return true;
    if(!memcmp(&data,&previous,sizeof(data))){dirty=false;return true;}
    if(writable&&p.putBytes("box1",&data,sizeof(data))==sizeof(data)){previous=data;dirty=false;return true;}
    saveAfter=now+60000;return false;
}
struct Snapshot {
    Selection sel;
    uint32_t pats,harvest;
    uint8_t mode,fest,star,ripe;
    bool quiz,ready;
};
static void capture(Snapshot &s){
    s.sel=view();s.mode=data.mode;s.fest=data.mode==Space?0:data.fest;
    s.star=quiz?255:data.star;s.quiz=quiz;s.ready=art!=nullptr;
    s.pats=(data.mode==Cats||data.mode==Dogs)?data.pats[data.mode-Cats]:0;
    s.harvest=data.harvest;s.ripe=ripe();
}
template<class Json> static void json(Json &j,const Snapshot &s){
    const auto &g=s.sel;
    j.append("\"game\":{\"mode\":%d,\"bg\":%d,\"style\":%d,\"mask\":%u,\"extra\":%d,\"fest\":%d,\"star\":%d,\"quiz\":%d,\"pats\":%u,\"harvest\":%u,\"ripe\":%d,\"ready\":%d,\"props\":[",
        s.mode,g.bg,g.style,unsigned(g.mask),g.extra,s.fest,s.star,s.quiz,unsigned(s.pats),unsigned(s.harvest),s.ripe,s.ready);
    for(int i=0;i<g.num;i++){
        const auto &p=g.props[i];j.append("%s[%u,%u,%u]",i?",":"",p.k,p.x,p.y);
    }
    j.append("]},");
}
static void skySelect(unsigned id){
    if(id!=data.star){drop(50+data.star);drop(74+data.star);}
    data.star=id;starAt=t()+12;quiz=false;
}
static void skyNext(){
    auto mask=view().mask;
    starPool&=mask;
    if(!starPool)starPool=mask;
    uint32_t other=starPool&~(1u<<data.star);
    if(!other&&(mask&(mask-1)))other=(starPool=mask)&~(1u<<data.star);
    const unsigned id=pick(other?other:mask);
    starPool&=~(1u<<id);skySelect(id);
}
static void plant(int i){
    auto &p=data.plots[i];p.crop=1+pick(data.game[Farm].mask);p.age=5;water[i]=4;
}
static void farmOp(int op,int target){
    for(int i=0;i<12;i++){
        if(target>=0&&target!=i)continue;
        auto &p=data.plots[i];
        if(op==0){if(!p.crop)plant(i);}
        if(op==1)water[i]=16;
        if(op==2&&p.crop)p.age=min(100,p.age+32);
        if(op==3&&p.crop&&p.age==100){p={};++data.harvest;}
    }
    if(op==5)rainUntil=rainUntil>t()?0:t()+8;
}
static void start(int op,int x=120,int y=76,int target=-1);
static void tap(int x,int y);
static void changeBg(int i){
    auto &g=view();if(g.bg<3)drop((data.mode-1)*3+g.bg);
    g.bg=i;pond::rotationPlan.sceneAt=millis();
}
static bool command(unsigned op,unsigned a,unsigned b){
    if(!art||op>10)return false;
    const int m=data.mode;
    auto &g=view();
    if(!op){
        if(a>Space)return false;
        if(a!=m){
            clear();data.mode=a;quiz=false;lit=-1;
            if(a==Space)starAt=t()+12;
        }
    }else if(op==5){
        if(m==Space||a>5)return false;
        if(data.fest)drop(43+data.fest);
        data.fest=a;
    }else if(!m)return false;
    else switch(op){
        case 1:if(a>=6||m==Space)return false;changeBg(a);break;
        case 2:if(a>=3)return false;g.style=a;pond::rotationPlan.styleAt=millis();break;
        case 3:
            if(!a||a>choices(m))return false;
            g.mask=a;
            if(m==Space){
                starPool=0;
                if(!(a&(1u<<data.star)))skySelect(pick(a));
            }
            break;
        case 4:if(a>1)return false;g.extra=a;break;
        case 6:if(a>7)return false;start(a);break;
        case 7:if(a>=W||b>=H)return false;tap(a,b);break;
        case 8:case 9:{
            if(m==Space||a>=6)return false;
            int j=0;while(j<g.num&&g.props[j].k!=a)++j;
            if(op==9){
                if(j==g.num||(b&255)>=W||(b>>8)>=H)return false;
                g.props[j]={uint8_t(a),uint8_t(b),uint8_t(b>>8)};
            }else if(b==2)g.num=0;
            else if(b==0&&j<g.num){
                --g.num;for(;j<g.num;j++)g.props[j]=g.props[j+1];
            }else if(b==1&&j==g.num&&j<3){
                const uint8_t x[]={120,47,193};
                const int cy=m==Farm?63:m==Fireworks?171:175;
                int slot=0;
                for(;slot<3;slot++){
                    bool used=false;
                    for(int k=0;k<g.num;k++)if(abs(int(g.props[k].x)-x[slot])<39&&abs(int(g.props[k].y)-cy)<42)used=true;
                    if(!used)break;
                }
                g.props[g.num++]={uint8_t(a),x[slot%3],uint8_t(cy)};
            }else if(b>1||(b==1&&j>=3))return false;
            break;
        }
        case 10:if(m!=Space||a>=24)return false;g.mask|=1u<<a;skySelect(a);break;
        default:return false;
    }
    change();return true;
}
static void tick(uint32_t now){
    if(!data.mode){pond::rotationPlan.tick(now);return;}
    auto &p=pond::rotationPlan;auto &g=view();
    if(ascii::cycle&&now-p.sceneAt>=p.sceneMinutes*60000u){
        p.sceneAt=now;if(data.mode!=Space){changeBg((g.bg+1)%6);change();}
    }
    if(p.styles&&now-p.styleAt>=p.styleMinutes*60000u){
        p.styleAt=now;g.style=(g.style+1)%3;change();
    }
}
} // namespace boxgame
#include "boxdraw.h"
