#pragma once
// HTTP 服务在同一任务串行处理请求。写操作通过主循环队列提交后才返回新目录。
static void packageList(Json &j){
    const auto *db=packages::db;
    bool valid=db&&db->ready;
#ifdef CYBER_S3_BANK
    j.append("\"bank\":{\"layout\":\"%08x\",\"capacity\":%u,\"bytes\":%u},",
             unsigned(resource_map::layoutId),unsigned(resource_map::capacity),
             unsigned(resource_map::usedBytes()));
#endif
    j.append("\"bundles\":{\"format\":\"CBP2-S3\",\"ready\":%d,\"revision\":%u,\"total\":%u,\"free\":%u,"
             "\"undo\":%d,\"reserved\":%u,\"items\":[",
             valid,valid?unsigned(db->disk.serial):0u,packages::pages*packages::page,valid?db->freeBytes():0u,
             valid?db->rollbackSlot():-1,valid?unsigned(db->disk.bytes[packages::undo]):0u);
    bool comma=false;
    for(unsigned i=0;i<packages::slots;++i)if(packages::has(i)){
        const auto &m=db->items[i];
        unsigned custom=0;
        for(unsigned k=0;k<packages::imageCount(m);k++)
            if(m.image[k].bytes&&(m.mode==packages::sceneMode||m.artCrc[k]!=originalArtCrc[m.mode][k]))custom|=1u<<k;
        j.append("%s{\"slot\":%u,\"mode\":%u,\"bytes\":%u,\"id\":",comma?",":"",i,unsigned(m.mode),unsigned(db->disk.bytes[i]));
        j.string(m.id);j.append(",\"name\":");j.string(m.name);
        j.append(",\"version\":");j.string(m.version);j.append(",\"custom\":%u,\"artMask\":%u}",custom,unsigned(m.artMask));
        comma=true;
    }
#ifdef CYBER_PLAY_ABI
    j.append("],\"viewApi\":1,\"playAbi\":1,\"module\":%u,\"moduleError\":%u,\"codeBytes\":%u,\"dataBytes\":%u,",
             boxgame::modules::loaded,boxgame::modules::failure,boxgame::modules::capacity,boxgame::modules::localBytes);
#ifdef CYBER_FISH_ABI
    j.append("\"fishApi\":1,\"fishReady\":%d,",valid&&packages::has(0)&&db->items[0].play.bytes?1:0);
#endif
    j.append("\"scope\":2,");
#else
    j.append("],\"scope\":2,");
#endif
    j.append("\"sceneApi\":3,\"sceneLive\":1,\"hidden\":%llu,\"decor\":[",valid?(unsigned long long)packages::hiddenDecor(db->disk):0ull);
    for(unsigned i=0;i<packages::decorCount;i++){
        if(i)j.append(",");
        j.string(valid?db->disk.picture[i].name:"");
    }
    j.append("],\"own\":[%u,%u],\"private\":[%u,%u]},",
             unsigned(packages::owned(packages::selected,false)),unsigned(packages::owned(packages::selected,true)),
             unsigned(packages::privateMask(false)),unsigned(packages::privateMask(true)));
}
#ifdef CYBER_FISH_ABI
// 两个端点共用签名检查。只服务与当前代相符的只读副本，写入后强制重取。
static esp_err_t fishResource(httpd_req_t *r,bool menu){
    if(catalogBusy())return fail(r,"503 Service Unavailable","busy");
    if(!packages::has(0))return fail(r,"404 Not Found","aquarium");
    auto *db=packages::db;
    const auto &m=db->items[0];
    if(!m.play.bytes)return fail(r,"404 Not Found","module");
    char query[96],rev[11],expected[11];snprintf(expected,sizeof(expected),"%u",unsigned(db->disk.serial));
    if(httpd_req_get_url_query_str(r,query,sizeof(query))==ESP_OK&&
       httpd_query_key_value(query,"rev",rev,sizeof(rev))==ESP_OK&&strcmp(rev,expected))
        return fail(r,"409 Conflict","changed");
    auto f=menu?m.fishUI:m.preview;
    auto *code=db->load(0,m.play),*asset=db->load(0,f);
    playabi::Header h;
    bool ok=code&&asset&&playabi::authenticate(code,m.play.bytes,0,h)&&
        (menu?playabi::matchesMenu(code,m.play.bytes,asset,f.bytes):
              playabi::matchesView(code,m.play.bytes,asset,f.bytes));
    free(code);
    if(!ok){free(asset);return fail(r,"503 Service Unavailable","module");}
    httpd_resp_set_type(r,menu?"application/json":"application/wasm");
    if(!menu)httpd_resp_set_hdr(r,"Content-Encoding","gzip");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    auto rc=httpd_resp_send(r,(const char*)asset,f.bytes);
    free(asset);return rc;
}
#endif
static esp_err_t downloadPackage(httpd_req_t *r){
    if(catalogBusy())return fail(r,"503 Service Unavailable","busy");
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    char query[64],id[5];
    if(httpd_req_get_url_query_str(r,query,sizeof(query))!=ESP_OK)return fail(r,"400 Bad Request","slot");
#ifdef CYBER_PLAY_ABI
    const bool byMode=httpd_query_key_value(query,"mode",id,sizeof(id))==ESP_OK;
    if(!byMode)
#endif
    if(httpd_query_key_value(query,"slot",id,sizeof(id))!=ESP_OK)return fail(r,"400 Bad Request","slot");
    char *e=nullptr;unsigned long slot=strtoul(id,&e,10);
#ifdef CYBER_PLAY_ABI
    if(byMode&&(e==id||*e||slot==0||slot>=9))return fail(r,"400 Bad Request","mode");
#endif
    if(e!=id&&!*e&&packages::isPicture(slot)&&packages::hasDecoration(slot)){
        httpd_resp_set_type(r,"application/octet-stream");
        httpd_resp_set_hdr(r,"Cache-Control","no-store");
        return httpd_resp_send(r,(const char*)packages::db->pixels[slot-packages::decorFirst],packages::decorSize);
    }
    if(e==id||*e||!packages::has(slot))return fail(r,"404 Not Found","package");
    auto *db=packages::db;
    // 旧版缩略图和整包导出仍可省略 rev。预览只提供已验证的场景表与图集，
    // 拒绝在分次下载途中跨槽或跨目录版本拼装资源。绝不把 Lua 发给绘图模块。
    char rev[11],kind[9];
    const esp_err_t version=httpd_query_key_value(query,"rev",rev,sizeof(rev));
    if(version!=ESP_ERR_NOT_FOUND){
        char expected[11];snprintf(expected,sizeof(expected),"%u",unsigned(db->disk.serial));
        if(version!=ESP_OK||strcmp(expected,rev))return fail(r,"409 Conflict","changed");
    }
    const esp_err_t asset=httpd_query_key_value(query,"live",kind,sizeof(kind));
#ifdef CYBER_PLAY_ABI
#ifdef CYBER_FISH_ABI
    if(!slot&&asset==ESP_OK&&!strcmp(kind,"fish")&&version==ESP_OK)return fishResource(r,true);
#endif
    const bool proof=asset==ESP_OK&&!strcmp(kind,"proof");
    if(asset==ESP_OK&&(proof||!strcmp(kind,"view"))&&(byMode||version==ESP_OK)){
        unsigned m=db->items[slot].mode;
        const unsigned source=db->items[slot].preview.bytes?slot:m;
        if(!m||m>=9||!packages::has(source))return fail(r,"404 Not Found","view");
        auto file=db->items[source].preview;
        auto *data=proof?nullptr:db->load(source,file);
        httpd_resp_set_type(r,"application/octet-stream");
        if(proof||!data||!playabi::pictureModule(data,file.bytes,m)){
            auto code=db->items[source].play;
            auto *raw=db->load(source,code);
            playabi::Header h;
            if(!raw||!playabi::authenticate(raw,code.bytes,m,h)||
               (!proof&&(!data||!playabi::matchesView(raw,code.bytes,data,file.bytes)))){
                free(raw);free(data);return fail(r,"503 Service Unavailable","view");
            }
            if(proof){
                httpd_resp_set_hdr(r,"Cache-Control","no-store");
                auto rc=httpd_resp_send(r,(const char*)raw+code.bytes-137,64);
                free(raw);return rc;
            }
            free(raw);
        }
        httpd_resp_set_hdr(r,"Content-Encoding","deflate");
        httpd_resp_set_hdr(r,"Cache-Control","no-store");
        auto rc=httpd_resp_send(r,(const char*)data,file.bytes);
        free(data);return rc;
    }
    if(byMode)return fail(r,"400 Bad Request","mode");
#endif
    if(asset!=ESP_ERR_NOT_FOUND){
        const auto &m=db->items[slot];
        if(asset!=ESP_OK||version!=ESP_OK||m.mode!=packages::sceneMode)
            return fail(r,"400 Bad Request","scene");
        const bool atlas=!strcmp(kind,"atlas");
        if(!atlas&&strcmp(kind,"program"))return fail(r,"400 Bad Request","part");
        const auto file=atlas?m.scene.atlas:m.scene.program;
        if(!file.bytes||file.bytes>(atlas?524800u:8192u))return fail(r,"503 Service Unavailable","scene");
        auto *data=db->load(slot,file);
        if(!data)return fail(r,"503 Service Unavailable","memory");
        httpd_resp_set_type(r,"application/octet-stream");
        if(atlas)httpd_resp_set_hdr(r,"Content-Encoding","deflate");
        httpd_resp_set_hdr(r,"Cache-Control","no-store");
        auto rc=httpd_resp_send(r,(const char*)data,file.bytes);
        free(data);return rc;
    }
    if(httpd_query_key_value(query,"bg",id,sizeof(id))==ESP_OK){
        const auto bg=strtoul(id,&e,10);
        if(e==id||*e||bg>=packages::imageCount(db->items[slot])||!db->items[slot].image[bg].bytes)return fail(r,"400 Bad Request","bg");
        unsigned n=0;
        auto *data=packages::image(slot,bg,n);
        if(!data)return fail(r,"503 Service Unavailable","memory");
        httpd_resp_set_type(r,"application/octet-stream");
        httpd_resp_set_hdr(r,"Content-Encoding","deflate");
        httpd_resp_set_hdr(r,"Cache-Control","no-store");
        auto rc=httpd_resp_send(r,(const char*)data,n);
        free(data);return rc;
    }
    unsigned length=db->disk.bytes[slot];
    auto *buf=db->load(slot,{0,length});
    if(!buf)return fail(r,"503 Service Unavailable","memory");
    httpd_resp_set_type(r,"application/zip");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    auto result=httpd_resp_send(r,(const char*)buf,length);
    free(buf);return result;
}
