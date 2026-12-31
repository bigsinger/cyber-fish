#pragma once
// 宿主负责跨插件调用和会话归属。这里只在日历请求时查一次目录，每帧仅读计数。
// 网络任务、MP3 解码和音频缓冲仍由网络电台独占。两个插件都可独立停用。
#define CYBERBOX_CALENDAR_STREAM 1
namespace calendarAudio {
enum Result { Active, Finished, Dismissed, Failed };
struct Session {
    bool active,alarm;
    unsigned ticket,kind,frames;
    uint32_t deadline,last,duration;
};
static Session stream{};
static __attribute__((noinline,noclone)) void cancel(){
    if(!stream.active)return;
    stream.active=false;
    if(services::radio()&&boxRadio::selection.load()==stream.ticket)boxRadio::stop();
}
static __attribute__((noinline,noclone)) bool begin(uint32_t ref,bool alarm,unsigned kind,unsigned seconds,uint32_t now){
    if(!ref||!services::radio()||(services::voice()&&boxVoice::active()))return false;
    unsigned ticket;
    if(!boxRadio::schedule(ref,alarm,ticket))return false;
    stream={true,alarm,ticket,kind,0,now+8000u,now,seconds*1000u};
    return true;
}
static __attribute__((noinline,noclone)) Result poll(uint32_t now){
    auto &s=stream;
    if(!services::radio())return Failed;
    if(s.ticket!=boxRadio::selection.load()){
        if(boxRadio::dismissed.load()==s.ticket||(!s.alarm&&boxRadio::busy()))return Dismissed;
        return Failed;
    }
    if(!boxRadio::busy())return Failed;
    // 切台时要等前一条连接退完，不能误用它的解码计数。
    unsigned n=boxRadio::pending.load()?0:boxRadio::decoded.load();
    if(n&&n!=s.frames){
        if(!s.frames)s.deadline=now+s.duration;
        s.frames=n;s.last=now;
    }
    if(int32_t(now-s.deadline)>=0)return s.frames?Finished:Failed;
    if(s.frames&&now-s.last>=2000)return Failed;
    return Active;
}
static unsigned secondsLeft(uint32_t now){
    if(!stream.frames)return stream.duration/1000;
    const int32_t left=int32_t(stream.deadline-now);
    return left>0?unsigned(left+999)/1000:0;
}
}
