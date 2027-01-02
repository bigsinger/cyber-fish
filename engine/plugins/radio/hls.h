// Player 成员。串行读取清单和分片，始终只开一个网络连接，不暂存整段节目。
    StreamList *lists=nullptr;
    char effective[urlMax+1];
    bool piece=false,manifest=false,classified=false,reload=false,transport=false;
    uint8_t prefix[10];
    unsigned prefixSize=0,pieceBytes=0,resume=0,accounted=0;

    void accountBuffers(){
#ifdef CYBERBOX_PLUGIN_METER
        unsigned size=(lists?sizeof(StreamList):0)+radioaac::Decoder::heapBytes();
        services::meter::psram(1,int(size)-int(accounted));
        accounted=size;
#endif
    }
    void freeBuffers(){
        aac.end();
#ifdef ESP_PLATFORM
        if(lists){lists->~StreamList();free(lists);}
#else
        delete lists;
#endif
        lists=nullptr;
        accountBuffers();
    }
    bool makeList(){
        if(lists)return true;
#ifdef ESP_PLATFORM
        void *mem=heap_caps_malloc(sizeof(StreamList),MALLOC_CAP_8BIT|MALLOC_CAP_SPIRAM);
        if(mem)lists=new(mem) StreamList{};
#else
        lists=new StreamList{};
#endif
        if(!lists){hardError="播放列表内存不足";return false;}
        accountBuffers();
        return true;
    }
    bool suffix(const char *ext)const{
        const unsigned n=strcspn(url.path,"?"),k=strlen(ext);
        return n>=k&&!strncasecmp(url.path+n-k,ext,k);
    }
    bool body(const uint8_t *p,unsigned n){
        if(!n)return true;
        if(manifest){
            if(!lists->append(p,n)){hardError="播放列表超过 64 KiB 或内容无效";return false;}
            return true;
        }
        if(!piece)return push(p,n);
        if(resume){
            unsigned skip=resume<n?resume:n;
            resume-=skip;p+=skip;n-=skip;
            if(!n)return true;
        }
        pieceBytes+=n;
        if(!transport)return push(p,n);
        if(lists->ts.feed(p,n,[this](const uint8_t *data,unsigned size){return push(data,size);}))return true;
        if(lists->ts.error)hardError=lists->ts.error;
        return false;
    }
    bool classify(){
        classified=true;
        const unsigned bom=prefixSize>=3&&!memcmp(prefix,"\xef\xbb\xbf",3)?3:0;
        bool header=prefixSize>=bom+7&&!memcmp(prefix+bom,"#EXTM3U",7);
        if(piece){
            if(header||http.playlist){hardError="分片地址返回了播放列表";return false;}
            transport=http.transport||suffix(".ts")||prefix[0]==0x47;
        }else if(header||http.playlist||suffix(".m3u8")||suffix(".m3u")||reload){
            if(!makeList())return false;
            manifest=true;lists->bytes=0;lists->text[0]=0;
            probeAllowed=false;
        }else if(!live&&!received){
            quick=cdn&&broadcast();
            if(quick)targetMs.store(quickStartMs);
        }
        return body(prefix,prefixSize);
    }
    bool ingest(const uint8_t *p,unsigned n,uint32_t first){
        if(!classified){
            while(n&&prefixSize<sizeof(prefix)){prefix[prefixSize++]=*p++;--n;}
            if(prefixSize<sizeof(prefix))return true;
            if(!classify())return false;
        }
        if(!piece&&!manifest&&!live&&!quick&&broadcast()){
            if(shortPrefix)reserveMs(12000);
            if(millis()-first>10000&&inputMs.load()<5000)reserveMs(18000);
        }
        return body(p,n);
    }
    bool finishBody(){
        if(!classified&&prefixSize&&!classify())return false;
        if(!classified||resume){lastDrop.store("disconnect");return false;}
        if(piece&&transport&&!lists->ts.finish()){hardError=lists->ts.error;return false;}
        return true;
    }
    bool waitFor(uint32_t until){
        while(!halted()&&onlineLink.load()&&!badFrame.load()){
            if(int32_t(until-millis())<=0)return true;
            vTaskDelay(pdMS_TO_TICKS(25));
        }
        return false;
    }
    bool part(const char *link,bool segment){
        // 同一序号重试时略过已交给解包器的字节，保留未完成的 TS 包及音频帧。
        piece=segment;reload=!piece;pieceBytes=0;
        for(unsigned retry=0;retry<3;++retry){
            if(retry){
                if(!waitFor(millis()+retry*300))return false;
                retries.fetch_add(1);
            }
            resume=pieceBytes;
            if(fetch(link))return true;
            if(hardError||badFrame.load()||halted()||!onlineLink.load())break;
        }
        return false;
    }
    bool media(){
        auto &s=*lists;
        const Playlist &list=s.list;
        if(!list.targetMs||list.targetMs>3600000u){hardError="直播清单目标时长超出范围";return false;}
        if(!s.follow){
            unsigned i=list.count;uint64_t total=0;
            // 从直播末端向前回退约三个目标段，留出下载和刷新余量。
            if(!list.ended)while(i&&total<3*list.targetMs)total+=list.items[--i].ms;
            s.next=list.items[list.ended?0:i].seq;
            s.follow=true;s.lastNew=millis();
        }
        bool changed=false;
        for(unsigned i=0;i<list.count;++i){
            const auto &item=list.items[i];
            if(item.seq<s.next)continue;
            if(item.seq!=s.next||item.discontinuity){
                if(item.seq!=s.next)skippedSegments.fetch_add(unsigned(item.seq-s.next));
                used=skipped=0;locked=false;s.ts.reset();
            }
            char link[urlMax+1];
            if(!resolveUrl(s.base,item.uri,link)){hardError="HLS 分片地址无效或 HTTPS 降级";return false;}
            uint64_t before=delivered;
            if(!part(link,true)){
                if(hardError||halted()||badFrame.load()||!onlineLink.load()||list.ended||++s.missed>=3)return false;
                skippedSegments.fetch_add(1);
                used=skipped=0;locked=false;s.ts.reset();
            }else{
                if(delivered==before&&++s.missed>=3){hardError="分片中未找到 AAC-LC 或 MP3";return false;}
                if(delivered!=before)s.missed=0;
                segments.fetch_add(1);
            }
            s.lastNew=millis();changed=true;
            if(item.seq==UINT64_MAX&&!list.ended){hardError="HLS 序号越界";return false;}
            s.next=item.seq+1;
        }
        if(!changed&&millis()-s.lastNew>list.targetMs*4+10000){
            hardError="直播列表已停止更新，请稍后重试";return false;
        }
        return true;
    }
    bool stream(bool tryTls){
        beginAttempt();delivered=0;piece=reload=false;resume=0;
        if(lists){
            lists->ts.reset();lists->missed=0;
            if(!live)lists->follow=false;
        }
        uint32_t loaded=millis();
        if(!fetch(source,tryTls))return false;
        unsigned depth=0;
        while(manifest){
            auto &s=*lists;
            auto &list=s.list;
            if(!list.parse(s.text)){hardError=list.error;return false;}
            strcpy(s.base,effective);
            if(list.kind!=ListKind::Media){
                if(++depth>4||reload){hardError="播放列表循环或层级过深";return false;}
                streamFormat.store(list.kind==ListKind::Master?"HLS":"M3U");
                char link[urlMax+1];
                unsigned i=0;
                while(i<list.count&&!resolveUrl(s.base,list.items[i].uri,link))++i;
                if(i==list.count||!strcmp(s.base,link)){hardError="播放列表中没有合适的地址";return false;}
                loaded=millis();
                if(!fetch(link))return false;
                continue;
            }
            streamFormat.store("HLS");
            matchTail=false;
            if(!live){quick=true;targetMs.store(quickStartMs);}
            accountBuffers();
            const unsigned previous=segments.load();
            if(!media())return false;
            if(list.ended)break;
            const unsigned delay=list.targetMs/(segments.load()==previous?2:1);
            if(!waitFor(loaded+(delay<500?500:delay)))return false;
            loaded=millis();
            if(!part(s.base,false))return false;
        }
        if(!received&&!live){hardError="该地址没有可播放的 MP3 或 AAC-LC 音频";return false;}
        return live||begin();
    }
