#pragma once
// Player 内部实现。只为同台、同协议的公开蜻蜓直播准备一个短时副本。
// 工作任务拥有独立的 socket、解析器和临时数据，交付前不碰原连接及解码器。
    static constexpr unsigned spareStack=8192;
    struct Spare:Prefetch {
        Player *owner;
        esp_transport_handle_t net{};
        uint8_t packet[4096];
        std::atomic<bool> abort{false};
        std::atomic<int> result{0};
        bool fill(){
            if(abort.load()||owner->halted()||!onlineLink.load())return false;
            const auto &dest=owner->url;
            net=dest.tls?esp_transport_ssl_init():esp_transport_tcp_init();
            if(!net)return false;
            parser.reset();
            dial=millis();
            if(!owner->connectSource(net,dial,&abort))return false;
            linkMs=millis()-dial;
            char *request=reinterpret_cast<char*>(packet);
            int n=dest.request(request,sizeof(packet),true);
            if(!n||!owner->writeRequest(net,request,n,&abort))return false;
            while(!abort.load()&&!owner->halted()&&onlineLink.load()&&millis()-dial<11000){
                int k=esp_transport_read(net,reinterpret_cast<char*>(packet),sizeof(packet),180);
                if(owner->pendingTls(k)){vTaskDelay(pdMS_TO_TICKS(10));continue;}
                if(k<0)return false;
                if(!k)continue;
                if(!reads++)first=millis();
                bytes+=unsigned(k);
                if(!feed(packet,unsigned(k)))return false;
                if(sufficient(millis()))return true;
                if(millis()-first>6200)return false;
            }
            return false;
        }
#ifdef ESP_PLATFORM
        static void worker(void *ctx){
            auto *p=static_cast<Spare*>(ctx);
#ifdef CYBERBOX_PLUGIN_METER
            services::meter::Scope fillTask(1,spareStack);
#endif
            const int outcome=p->fill()?1:-1;
#ifdef CYBERBOX_PLUGIN_METER
            fillTask.leave();
#endif
            // 发布后主任务可以回收该对象；此后只在常驻引擎代码中退出。
            p->result.store(outcome);
            services::departed(1);
        }
#endif
    };
    Spare *spare=nullptr;
    uint32_t lastProbe=0,holdAt=0;
    void disposeSpare(){
        if(!spare)return;
        spare->abort.store(true);
        while(!spare->result.load())vTaskDelay(pdMS_TO_TICKS(10));
        if(spare->net)esp_transport_destroy(spare->net);
#ifdef CYBERBOX_PLUGIN_METER
        services::meter::psram(1,-int(sizeof(Spare)));
#endif
        spare->~Spare();free(spare);spare=nullptr;
        holdAt=0;standby.store(false);
    }
    void requestSpare(uint32_t now){
#ifdef ESP_PLATFORM
        if(spare||bitrate.load()>144||(lastProbe&&now-lastProbe<14000))return;
        lastProbe=now;
        // 留出主栈、屏幕和现有解码器的片内余量。内存不足时仍可单连接播放。
        if(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<24576)return;
        void *p=heap_caps_malloc(sizeof(Spare),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        if(!p)return;
        spare=new(p) Spare;
#ifdef CYBERBOX_PLUGIN_METER
        services::meter::psram(1,sizeof(Spare));
#endif
        spare->owner=this;spare->hz=hz;
        services::tasks[1].fetch_add(1);
        if(xTaskCreatePinnedToCore(Spare::worker,"radio-fill",spareStack,spare,tskIDLE_PRIORITY+3,nullptr,0)!=pdPASS){
            services::tasks[1].fetch_sub(1);
            spare->result.store(-1);disposeSpare();return;
        }
        standby.store(true);probes.fetch_add(1);
#else
        (void)now;
#endif
    }
    bool inHistory(const uint8_t *p,unsigned n,unsigned m)const{
        if(n==m&&!memcmp(p,p+n,n))return false;
        for(unsigned i=2;i<=count;++i)
            if(same(i,p,n)&&same(i-1,p+n,m))return true;
        return false;
    }
    // 从后备流中找到主连接最后一对内容不同的帧。没有重合时仅在原流确实
    // 无法维持播放时切到直播点。若新连接只包含旧帧，保留原流。
    bool fresh(const Prefetch &s,unsigned &offset,unsigned &skippedFrames)const{
        offset=s.start;skippedFrames=0;
        unsigned previous=0,penultimate=0,frames=0;
        for(unsigned i=s.start;i<s.parsed;){
            boxMp3::Info f={};
            const unsigned n=boxMp3::frameSize(s.data+i,f);
            if(!n||n>s.parsed-i)return false;
            if(count>=2&&frames&&same(1,s.data+i,n)&&same(2,s.data+previous,i-previous)&&
               (n!=i-previous||memcmp(s.data+i,s.data+previous,n))){
                offset=i+n;skippedFrames=frames+1;
            }
            penultimate=previous;previous=i;i+=n;++frames;
        }
        if(!frames||frames==skippedFrames)return false;
        unsigned available=s.samples/frames*(frames-skippedFrames);
        if(available<hz)return false;
        if(!skippedFrames&&count>=2){
            // 以已播放历史开头却不含最新帧，可能是落后的节点。
            boxMp3::Info a={},b={};
            const unsigned n=boxMp3::frameSize(s.data+s.start,a);
            const unsigned m=boxMp3::frameSize(s.data+s.start+n,b);
            // 当开头已经滑出历史窗口，末尾仍可能完全是旧内容。
            if(inHistory(s.data+s.start,n,m)||
               inHistory(s.data+penultimate,previous-penultimate,s.parsed-previous))return false;
        }
        return true;
    }
    bool takeover(esp_transport_handle_t &net,uint32_t &first,uint32_t &last){
        unsigned offset=0,overlap=0;
        if(!fresh(*spare,offset,overlap))return false;
        // 任务已经交出所有权。只在主接收线程中切流，声道、播放计数与 FIFO 保持不变。
        esp_transport_destroy(net);
        net=spare->net;spare->net={};
        http=spare->parser;
        first=spare->first;last=millis();
        used=repeat=skipped=received=0;locked=matchTail=false;
        flow.reset();
        attemptBytes.store(spare->bytes);readCount.store(spare->reads);
        wireBytes.fetch_add(spare->bytes);duplicates.fetch_add(overlap);
        connectMs.store(spare->linkMs);firstByteMs.store(first-spare->dial-spare->linkMs);
        inputSpanMs.store(last-first);waitMs.store(0);handoffs.fetch_add(1);
        while(offset<spare->size){
            unsigned n=spare->size-offset;
            if(n>sizeof(packet))n=sizeof(packet);
            if(!push(spare->data+offset,n))return false;
            offset+=n;
        }
        inputMs.store(unsigned(uint64_t(received)*1000/hz));
        return true;
    }
    bool manageSpare(esp_transport_handle_t &net,uint32_t &first,uint32_t &last,bool broken){
        const uint32_t now=millis();
        const unsigned left=bufferedMs();
        bool weak=broken||flow.weak(now,left);
        if(!spare){
            if(!broken&&weak)requestSpare(now);
            return false;
        }
        if(broken){
            // 原连接已断时给正在接收的副本短暂交付机会，禁止与下一次重连竞用 TLS。
            while(!spare->result.load()&&!halted()&&onlineLink.load()&&millis()-now<4000)
                vTaskDelay(pdMS_TO_TICKS(15));
            if(!spare->result.load())return false;
        }else if(!spare->result.load()){
            if(left>6000)spare->abort.store(true);
            return false;
        }
        // 已经自行恢复且有余量时不跳台。仅在原流仍慢或已断时接管。
        bool useful=weak&&(broken||left<1500||now-flow.changed>=1500||flow.pct<70);
        if(!useful&&left<4000&&spare->result.load()>0&&!spare->abort.load()){
            if(!holdAt)holdAt=now;
            if(now-holdAt<1000)return false;
        }
        bool ok=spare->result.load()>0&&useful&&!halted()&&onlineLink.load()&&takeover(net,first,last);
        disposeSpare();
        return ok;
    }
