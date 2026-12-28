#pragma once
static bool hasNvs=false;
static uint32_t saveAt,careSaveAt;
static bool dirty;
static void changed(){dirty=true;saveAt=millis()+2300;}
#ifdef CARE_ELEMENTS
static constexpr char saveKey[]="pets3";
#else
static constexpr char saveKey[]="pets2";
#endif
static bool tankWritable=false;
#ifdef FISH_8266_STORE
// 在 8266 上按块比较闪存，少存一份常驻的 29 只宠物快照。
// 这里是全新的存档区，没有需要迁移的 ESP32 NVS。
static bool saveTank(){
    careSaveAt=millis()+300000;
    if(!tankWritable||!care::valid(care::data))return false;
    constexpr size_t size=sizeof(care::data);
    return prefs.matches(saveKey,&care::data,size)||prefs.putBytes(saveKey,&care::data,size)==size;
}
static bool loadTank(){
    care::init();careSaveAt=millis()+300000;
    if(!hasNvs)return false;
    constexpr size_t size=sizeof(care::data);
    if(prefs.isKey(saveKey)&&(prefs.getBytesLength(saveKey)!=size||
       prefs.getBytes(saveKey,&care::data,size)!=size||!care::valid(care::data))){
        care::init();return false;
    }
    tankWritable=true;
    return true;
}
#else
static care::Save previous;
static bool saveTank(){
    careSaveAt=millis()+300000;
    if(!tankWritable || !care::valid(care::data))return false;
    if(!memcmp(&care::data,&previous,sizeof(previous)))return true;
    if(prefs.putBytes(saveKey,&care::data,sizeof(previous))!=sizeof(previous))return false;
    previous=care::data;return true;
}
// Only a missing V2 key permits migration. A damaged or newer record must not
// be overwritten by the starter tank on the next periodic save.
static bool loadTank(){
    care::init();
    careSaveAt=millis()+300000;
    nvs_handle_t handle;
    if(!hasNvs || nvs_open("lagoon",NVS_READONLY,&handle)!=ESP_OK)return false;
    size_t bytes=sizeof(previous);
    esp_err_t result=nvs_get_blob(handle,saveKey,&previous,&bytes);
    if(result!=ESP_ERR_NVS_NOT_FOUND){
        nvs_close(handle);
        if(result!=ESP_OK || bytes!=sizeof(previous) || !care::valid(previous))return false;
        care::data=previous;
        tankWritable=true;
        return true;
    }
#ifdef CARE_ELEMENTS
    // 旧版 v2 镜像只在迁移时使用。不要把 1764 B 和 v1 缓冲同时留在任务栈。
    union Legacy {care::SaveV2 v2;care::SaveV1 v1;} old;
    bytes=sizeof(old.v2);
    result=nvs_get_blob(handle,"pets2",&old.v2,&bytes);
    if(result!=ESP_ERR_NVS_NOT_FOUND){
        nvs_close(handle);
        if(result!=ESP_OK||bytes!=sizeof(old.v2)||!care::migrate(old.v2,care::data))return false;
        tankWritable=true;
        return saveTank();
    }
    auto &legacy=old.v1;
#else
    care::SaveV1 legacy;
#endif
    bytes=sizeof(legacy);
    result=nvs_get_blob(handle,"pets",&legacy,&bytes);
    nvs_close(handle);
    if(result==ESP_ERR_NVS_NOT_FOUND){
        tankWritable=true;
        return true;
    }
    if(result!=ESP_OK || bytes!=sizeof(legacy) || !care::migrate(legacy,care::data))return false;
    tankWritable=true;
    return saveTank(); // Keep the legacy key intact for rollback.
}
#endif
