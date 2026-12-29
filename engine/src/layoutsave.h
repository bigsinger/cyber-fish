#pragma once
static void persistLayout(uint32_t now){
#ifdef CYBERBOX_SPEAKER
    // 触发记录优先单独保存，避免自动关闭的一次性闹钟因重启再响。
    static uint32_t retry=0;
    if(hasNvs&&boxSound::clockDirty&&(!retry||int32_t(now-retry)>=0)){
        if(boxSound::saveAlarms(prefs))retry=0;
        else{retry=now+30000;remote::saved=false;}
    }
#endif
    if(dirty && int32_t(now-saveAt)>=0){
        // Keep the old three style bits and use the spare top bit for styles 8..15.
        uint32_t opt=pond::scene|((pond::style&7)<<5)|(uint32_t(pond::style&8)<<28)|(rotation<<8)|(!pond::autoPlay<<10)|
           (pond::mirror<<11)|(lan::locked<<12)|(pond::brightness<<13)|(ascii::design<<20)|
           (ascii::cycle<<30);
        bool settings=hasNvs && (prefs.getUInt("layout3",0)==opt || prefs.putUInt("layout3",opt)==sizeof(opt));
        uint32_t plan=pond::rotationPlan.pack();
        settings=settings&&(prefs.getUInt("periods",0)==plan||prefs.putUInt("periods",plan)==sizeof(plan));
#ifdef CYBERBOX_XIAOZHI_154
        settings=settings&&(prefs.getBool("reflect",false)==panel::reflect||
                             prefs.putBool("reflect",panel::reflect)==1);
        settings=settings&&(prefs.getUChar("prism",panel::defaultPrism)==panel::prism||
                             prefs.putUChar("prism",panel::prism)==1);
#endif
#ifdef CYBERBOX_SPEAKER
        settings=settings&&boxSound::persist(prefs);
#endif
#ifdef CYBERBOX_C3
        settings=settings&&c3modes::save(prefs);
#endif
#if defined(CYBERBOX_S3) || defined(CYBERBOX_C3)
        settings=settings&&quiet::save(prefs)&&quiet::saveDisplay(prefs);
#endif
        bool components=hasNvs&&clockservice::save(prefs);
        remote::saved=saveTank()&&settings&&components;dirty=false;
#ifdef CYBERBOX_C3
        if(hasNvs&&!settings){dirty=true;saveAt=now+60000;}
#endif
    }else if(!dirty && int32_t(now-careSaveAt)>=0)remote::saved=saveTank();
}
