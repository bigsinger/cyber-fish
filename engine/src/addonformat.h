#pragma once
// API 1 服务包。所有偏移都以整个 ZIP 为界；只解到有上限的 PSRAM，绝不写入文件系统。
#include <cJSON.h>
namespace addons {
constexpr unsigned maxControls=10, maxFiles=15;
enum Permission:unsigned { Timer=1,Settings=2,Message=4,Sound=8,Radio=16,Http=32,Theme=64,SystemRead=128,Speech=256 };
static const char *const capabilities[]={"timer","settings","message.show","sound.play","radio.control","http.get","theme.read","system.read","tts.say"};
static bool text(const char *s,size_t limit,bool multiline=false){
    if(!s||strlen(s)>limit)return false;
    const auto *p=(const uint8_t*)s;
    while(*p){
        unsigned c=*p++;
        if(c<128){
            if(c<32&&!(multiline&&(c==9||c==10||c==13)))return false;
            continue;
        }
        if(c<194||c>244||(c==224&&*p<160)||(c==237&&*p>=160)||(c==240&&*p<144)||(c==244&&*p>=144))return false;
        for(int i=c<224?1:c<240?2:3;i;i--)if((*p++&192)!=128)return false;
    }
    return true;
}
static bool ident(const char *s,size_t limit,bool id=false){
    if(!s||*s<'a'||*s>'z'||strlen(s)>limit||strstr(s,"..")||!strcmp(s,"constructor")||!strcmp(s,"prototype"))return false;
    for(;*s;s++)if(!(*s>='a'&&*s<='z')&&!(*s>='0'&&*s<='9')&&*s!='-'&&*s!=(id?'.':'_'))return false;
    return true;
}
static bool domain(const char *s){
    if(!s||!strchr(s,'.')||strstr(s,"..")||strlen(s)>79)return false;
    for(const char *p=s;*p;p++)if(!(*p>='a'&&*p<='z')&&!(*p>='0'&&*p<='9')&&*p!='-'&&*p!='.')return false;
    const char *suffix=strrchr(s,'.')+1;
    return *suffix>='a'&&*suffix<='z'&&strcmp(suffix,"local")&&strcmp(suffix,"localhost");
}
static bool unique(const cJSON *o){
    for(auto a=o->child;a;a=a->next){
        if(a->string)for(auto b=a->next;b;b=b->next)if(!strcmp(a->string,b->string))return false;
        if(a->child&&!unique(a))return false;
    }
    return true;
}
static cJSON *parse(const char *s,unsigned size){
    if(!s||!size||strlen(s)!=size||!text(s,size,true)||strstr(s,"\\u0000"))return nullptr;
    bool quote=false;int depth=0;unsigned nodes=0;
    for(const char *p=s;*p;p++){
        if(quote&&*p=='\\'){if(!*++p)return nullptr;continue;}
        if(*p=='"')quote=!quote;
        if(quote)continue;
        if(*p=='['||*p=='{'){if(++depth>7)return nullptr;}
        if(*p==']'||*p=='}')--depth;
        if((*p==','||*p=='['||*p=='{')&&++nodes>150)return nullptr;
    }
    auto o=cJSON_ParseWithOpts(s,nullptr,1);
    if(!cJSON_IsObject(o)||!unique(o)){cJSON_Delete(o);return nullptr;}
    return o;
}
struct JsonDoc {
    cJSON *p;
    explicit JsonDoc(const char *s):p(s?parse(s,strlen(s)):nullptr){}
    ~JsonDoc(){cJSON_Delete(p);}
};
static cJSON *field(cJSON *o,const char *s){return cJSON_GetObjectItemCaseSensitive(o,s);}
static const char *str(cJSON *o,const char *s){
    auto v=field(o,s);return cJSON_IsString(v)?v->valuestring:"";
}
static bool integer(cJSON *v){return cJSON_IsNumber(v)&&v->valuedouble==v->valueint;}
struct File {
    char name[65];uint8_t *data;unsigned bytes;
};
struct Zip {
    File file[maxFiles];unsigned n;
    void clear(){while(n)free(file[--n].data);}
    File *find(const char *name){for(unsigned i=0;i<n;i++)if(!strcmp(file[i].name,name))return file+i;return nullptr;}
    const char *source(const char *name){
        auto f=find(name);
        return f&&f->bytes==strlen((const char*)f->data)?(const char*)f->data:nullptr;
    }
    static unsigned u16(const uint8_t *p){return p[0]+unsigned(p[1])*256;}
    static unsigned u32(const uint8_t *p){return u16(p)|(u16(p+2)<<16);}
    bool load(const uint8_t *b,unsigned len){
        if(!b||len<22||len>packages::pluginLimit)return false;
        auto end=b+len-22;
        unsigned files=u16(end+10),central=u32(end+16);
        if(u32(end)!=0x06054b50||u32(end+4)||u16(end+20)||files!=u16(end+8)||
           files<3||files>maxFiles||central>len-22||u32(end+12)!=len-22-central)return false;
        auto dir=b+central;
        unsigned pos=0,total=0;
        for(unsigned i=0;i<files;i++){
            if(end-dir<46||u32(dir)!=0x02014b50||u16(dir+34)||u32(dir+42)!=pos||
               (u16(dir+40)&0xf000)==0xa000||central-pos<30)return false;
            unsigned k=u16(dir+28),dlen=46+k+u16(dir+30)+u16(dir+32);
            auto h=b+pos;
            unsigned flags=u16(h+6),method=u16(h+8),compressed=u32(h+18),size=u32(h+22),head=30+k+u16(h+28);
            if(!k||k>64||unsigned(end-dir)<dlen||head>central-pos||compressed>central-pos-head||
               u32(h)!=0x04034b50||u16(h+26)!=k||memcmp(h+6,dir+8,20)||memcmp(h+30,dir+46,k)||
               (flags&~0x806u)||(method!=0&&method!=8)||size>65536||(total+=size)>131072)return false;
            char name[65];memcpy(name,h+30,k);name[k]=0;
            if(strlen(name)!=k||!text(name,k)||strpbrk(name,"\\:")||strstr(name,"..")||strstr(name,"//")||find(name))return false;
            bool asset=!strncmp(name,"assets/",7);
            unsigned maxLen=!strcmp(name,"manifest.json")?1536:!strcmp(name,"main.lua")?12288:!strcmp(name,"ui.json")?4096:asset?65536:0;
            if(!maxLen||size>maxLen||(!asset&&!size))return false;
            pos+=head;auto src=b+pos;pos+=compressed;dir+=dlen;
            if(asset&&name[k-1]=='/'&&!size)continue;
            auto data=(uint8_t*)ps_malloc(size+1);
            if(!data)return false;
            auto &f=file[n++];strcpy(f.name,name);f.bytes=size;f.data=data;
            if(!method){
                if(compressed!=size)return false;
                memcpy(data,src,size);
            }else if(!sceneStorage::inflateInto(src,compressed,data,size,false))return false;
            data[size]=0;
            if(esp_rom_crc32_le(0,data,size)!=u32(h+14))return false;
        }
        return pos==central&&dir==end&&source("manifest.json")&&source("ui.json")&&text(source("main.lua"),12288,true);
    }
};
enum Kind:uint8_t {Switch,Number,Select,Text,Button};
struct Control {
    char key[25],value[97],choices[12][49];int low,high;uint8_t count;Kind kind;
    bool accepts(const char *s)const{
        if(!text(s,96))return false;
        if(kind==Switch)return !strcmp(s,"0")||!strcmp(s,"1");
        if(kind==Number){
            if(!*s||strlen(s)>10)return false;
            char *end=nullptr;long long v=strtoll(s,&end,10);
            return !*end&&v>=low&&v<=high;
        }
        if(kind==Select){
            for(unsigned i=0;i<count;i++)if(!strcmp(choices[i],s))return true;
            return false;
        }
        return kind==Text;
    }
    bool init(cJSON *o){
        const char *type=str(o,"type"),*label=str(o,"label"),*k=str(o,"key");
        if(!ident(k,24)||!*label||!text(label,64))return false;
        strcpy(key,k);
        auto v=field(o,"default");
        if(!strcmp(type,"button")){kind=Button;return true;}
        if(!strcmp(type,"switch")){
            kind=Switch;
            if(!cJSON_IsBool(v))return false;
            strcpy(value,cJSON_IsTrue(v)?"1":"0");
        }else if(!strcmp(type,"number")){
            kind=Number;auto a=field(o,"min"),b=field(o,"max");
            if(!integer(a)||!integer(b)||!integer(v)||a->valueint< -100000000||b->valueint>100000000)return false;
            low=a->valueint;high=b->valueint;snprintf(value,sizeof(value),"%d",v->valueint);
        }else{
            if(!strcmp(type,"select")){
                kind=Select;auto opts=field(o,"options");
                if(!cJSON_IsArray(opts)||!cJSON_GetArraySize(opts)||cJSON_GetArraySize(opts)>12)return false;
                for(auto a=opts->child;a;a=a->next){
                    if(!cJSON_IsString(a)||!*a->valuestring||!text(a->valuestring,48))return false;
                    strcpy(choices[count++],a->valuestring);
                }
            }else if(!strcmp(type,"text"))kind=Text;
            else return false;
            if(!cJSON_IsString(v)||!text(v->valuestring,96))return false;
            strcpy(value,v->valuestring);
        }
        return accepts(value);
    }
};
struct Meta {
    // 目录只保留标题、权限和版本。运行时按实际控件数分配，表单原文借用已解包的 ui.json。
    char id[48],name[73],version[25],description[193],hosts[3][80];
    unsigned perms,controls;
    const char *ui;
    Control *c;
    void dropForm(){
        free(c);c=nullptr;controls=0;ui=nullptr;
    }
    Control *lookup(const char *k){for(unsigned i=0;i<controls;i++)if(!strcmp(k,c[i].key))return c+i;return nullptr;}
    bool init(Zip &z){
        JsonDoc manifest(z.source("manifest.json"));auto m=manifest.p;
        const char *key=str(m,"id"),*title=str(m,"name"),*ver=str(m,"version"),*desc=str(m,"description");
        if(!ident(key,47,true)||!strcmp(key,"radio")||!strcmp(key,"voice")||!*title||!*ver||!text(title,72)||
           !text(ver,24)||!text(desc,192)||!integer(field(m,"api"))||field(m,"api")->valueint!=1||
           strcmp(str(m,"entry"),"main.lua")||strcmp(str(m,"ui"),"ui.json"))return false;
        strcpy(id,key);strcpy(name,title);strcpy(version,ver);strcpy(description,desc);
        auto caps=field(m,"requires");
        if(!cJSON_IsArray(caps))return false;
        for(auto a=caps->child;a;a=a->next){
            if(!cJSON_IsString(a))return false;
            unsigned bit=0;
            for(unsigned i=0;i<sizeof(capabilities)/sizeof(*capabilities);i++)
                if(!strcmp(a->valuestring,capabilities[i]))bit=1u<<i;
            if(!bit||(perms&bit))return false;
            perms|=bit;
        }
        auto list=field(m,"hosts");
        if(perms&Http){
            if(!cJSON_IsArray(list)||!list->child||cJSON_GetArraySize(list)>3)return false;
            unsigned i=0;
            for(auto a=list->child;a;a=a->next){
                if(!cJSON_IsString(a)||!domain(a->valuestring))return false;
                strcpy(hosts[i++],a->valuestring);
            }
        }else if(list)return false;
        ui=z.source("ui.json");
        JsonDoc form(ui);auto a=field(form.p,"controls");
        if(!cJSON_IsArray(a))return false;
        const unsigned n=cJSON_GetArraySize(a);
        if(n>maxControls)return false;
        if(n){
            c=static_cast<Control*>(ps_calloc(n,sizeof(Control)));
            if(!c)return false;
        }
        for(auto p=a->child;p;p=p->next){
            if(lookup(str(p,"key"))||!c[controls].init(p)||(!(perms&Settings)&&c[controls].kind!=Button))return false;
            controls++;
        }
        return true;
    }
};
static_assert(sizeof(Meta)<=640,"stopped Lua service should only retain directory metadata");
}
