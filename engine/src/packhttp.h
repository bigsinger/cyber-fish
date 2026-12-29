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
            if(m.mode==packages::sceneMode||m.artCrc[k]!=originalArtCrc[m.mode][k])custom|=1u<<k;
        j.append("%s{\"slot\":%u,\"mode\":%u,\"bytes\":%u,\"id\":",comma?",":"",i,unsigned(m.mode),unsigned(db->disk.bytes[i]));
        j.string(m.id);j.append(",\"name\":");j.string(m.name);
        j.append(",\"version\":");j.string(m.version);j.append(",\"custom\":%u}",custom);
        comma=true;
    }
    j.append("],\"scope\":2,\"sceneApi\":3,\"hidden\":%llu,\"decor\":[",valid?(unsigned long long)packages::hiddenDecor(db->disk):0ull);
    for(unsigned i=0;i<packages::decorCount;i++){
        if(i)j.append(",");
        j.string(valid?db->disk.picture[i].name:"");
    }
    j.append("]},");
}
static esp_err_t downloadPackage(httpd_req_t *r){
    if(catalogBusy())return fail(r,"503 Service Unavailable","busy");
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    char query[48],id[5];
    if(httpd_req_get_url_query_str(r,query,sizeof(query))!=ESP_OK||
       httpd_query_key_value(query,"slot",id,sizeof(id))!=ESP_OK)return fail(r,"400 Bad Request","slot");
    char *e=nullptr;unsigned long slot=strtoul(id,&e,10);
    if(e!=id&&!*e&&packages::isPicture(slot)&&packages::hasDecoration(slot)){
        httpd_resp_set_type(r,"application/octet-stream");
        httpd_resp_set_hdr(r,"Cache-Control","no-store");
        return httpd_resp_send(r,(const char*)packages::db->pixels[slot-packages::decorFirst],packages::decorSize);
    }
    if(e==id||*e||!packages::has(slot))return fail(r,"404 Not Found","package");
    auto *db=packages::db;
    if(httpd_query_key_value(query,"bg",id,sizeof(id))==ESP_OK){
        const auto bg=strtoul(id,&e,10);
        if(e==id||*e||bg>=packages::imageCount(db->items[slot]))return fail(r,"400 Bad Request","bg");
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
