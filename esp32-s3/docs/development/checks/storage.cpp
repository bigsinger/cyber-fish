// 由 run.py 插入当前固件的读写代码。模拟空存储、旧档迁移、写入失败和重启。
#include "care.h"
#include <map>
#include <vector>
#include <string>
#include <cassert>
#include <cstdio>
using std::vector;
using std::string;
static std::map<string,vector<unsigned char>> vault;
static int err=0;
static bool noSpace=false;
static unsigned writes=0,opens=0,closes=0;
constexpr int ESP_OK=0,ESP_ERR_NVS_NOT_FOUND=1,NVS_READONLY=1;
using nvs_handle_t = int;
using esp_err_t = int;
static int nvs_open(const char*,int,int *h) { *h=11;opens++;return 0; }
static int nvs_get_blob(int h,const char *key,void *dest,size_t *len) {
    assert(h==11);
    if(err)return err;
    if(!vault.count(key))return ESP_ERR_NVS_NOT_FOUND;
    if(vault[key].size()>*len)return 2;
    *len=vault[key].size();memcpy(dest,vault[key].data(),*len);
    return ESP_OK;
}
static void nvs_close(int h){assert(h==11);closes++;}
static int millis(){return 30;}
static struct {
    size_t putBytes(const char* k,const void* data,size_t n){
        ++writes;
        if(noSpace)return 0;
        const unsigned char* p=(const unsigned char*)data;
        vault[k]=vector<unsigned char>(p,p+n);return n;
    }
} prefs;
// INSERT_BOARD_STORAGE
void boot(){
    memset(&previous,0,sizeof(previous));
    tankWritable=false;
    hasNvs=true;
}
int main(){
    boot();
    assert(loadTank() && care::data.count==6 && vault.empty());
    care::SaveV1 old={};
    old.nextId=444;old.version=care::formatV1;old.oxygen=38;old.aerator=true;old.count=6;old.stored=12;
    for(int k=0;k<18;k++){
        care::Pet &p=k<6?old.tank[k]:old.box[k-6];
        p.id=100+k;p.species=19-k;p.level=3;p.xp=7;p.hunger=82;
        memcpy(p.name,"name",5);
    }
    prefs.putBytes("pets",&old,sizeof(old));
    const auto oldBytes=vault["pets"];
    noSpace=true;boot();
    assert(!loadTank() && !vault.count("pets2") && care::data.count==6 && care::data.stored==12 && vault["pets"]==oldBytes);
    noSpace=false;assert(saveTank() && vault["pets2"].size()==1764 && vault["pets"]==oldBytes);

    for(int i=0;i<8;i++)assert(care::add(0,1,"new") && care::store(care::data.tank[6].id));
    for(int i=0;i<3;i++)assert(care::add(19,0,"more"));
    auto saved=care::data;
    assert(care::data.count==9 && care::data.stored==20);
    assert(saveTank() && vault["pets"]==oldBytes);
    boot();
    assert(loadTank() && !memcmp(&care::data,&saved,sizeof(saved)));
    const unsigned before=writes;
    assert(saveTank() && writes==before);
    vault["pets2"][0]=99;
    boot();
    assert(!loadTank() && !saveTank() && writes==before);
    vault["pets2"].resize(5700);
    boot();
    assert(!loadTank() && !saveTank() && writes==before);
    vault.erase("pets2");
    err=99;
    boot(); assert(!loadTank() && !saveTank() && writes==before);
    err=0;vault["pets"].resize(500);boot();
    assert(!loadTank() && !saveTank() && writes==before);
    vault["pets"]=oldBytes;boot();
    assert(loadTank() && vault.count("pets2") && vault["pets"]==oldBytes && care::data.stored==12);
    assert(opens==closes);puts("OK NVS missing, migration, full, retry, corrupt, unknown version, short, read error, no duplicate writes.");

    return 0;
}
