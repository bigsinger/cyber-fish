#pragma once
// HTTP 入口已检查本机来源和访问码。两个端口共用上传协议，均不需要把完整 ZIP 读入内存。
namespace portablehttp {
template<class Json> void status(Json &j){
#ifdef FISH_8266
#define PORTABLE_FIELD(fmt,...) j.add(PSTR(fmt), ##__VA_ARGS__)
#else
#define PORTABLE_FIELD(fmt,...) j.append(fmt, ##__VA_ARGS__)
#endif
    const auto &s=portableplay::store;
    PORTABLE_FIELD("\"portable\":{\"ready\":%d,\"revision\":%u,\"undo\":%d,\"bytes\":%u,\"limit\":%u",
        s.ready(),unsigned(s.revision()),s.canRollback(),s.size(),portableplay::maxBytes);
    if(s.ready()){
        const auto &m=s.meta();
        PORTABLE_FIELD(",\"id\":");j.string(m.id);
        PORTABLE_FIELD(",\"name\":");j.string(m.name);
        PORTABLE_FIELD(",\"version\":");j.string(m.version);
        PORTABLE_FIELD(",\"actions\":[");
        for(unsigned i=0;i<8;i++){
            if(i)PORTABLE_FIELD(",");
            j.string(s.action(i));
        }
        PORTABLE_FIELD("],\"durations\":[");
        for(unsigned i=0;i<8;i++)PORTABLE_FIELD("%s%u",i?",":"",unsigned(m.duration[i]));
        PORTABLE_FIELD("]");
    }
    PORTABLE_FIELD("},");
#undef PORTABLE_FIELD
}

// 与 S3 一样，前 8 字节为槽位和目录版本（小端）。回滚只传包头。
// 收到完整 ZIP 后再提交。单线程端直接提交，双任务端在帧边界切换。
template<size_t N,class Read,class Commit>
const char *receive(bool undo,size_t length,char (&buf)[N],Read read,Commit commit){
    static_assert(N>=1024,"HTTP upload buffer");
    auto &s=portableplay::store;
    auto *p=reinterpret_cast<uint8_t*>(buf);
    if(length>8+portableplay::maxBytes)return "413 Payload Too Large";
    if((undo?length!=8:length<108)||!read(p,8)||packages::u32(p))return "400 Bad Request";
    if(packages::u32(p+4)!=s.revision()||(undo&&!s.canRollback()))return "409 Conflict";
    if(!undo){
        length-=8;
        if(!s.begin(length))return "503 Service Unavailable";
        while(length){
            unsigned chunk=length>1024?1024:length;
            if(!read(p,chunk)){s.abort();return "400 Bad Request";}
            if(!s.append(p,chunk)){s.abort();return "503 Service Unavailable";}
            length-=chunk;
        }
    }
    return commit(undo)?nullptr:"422 Unprocessable Entity";
}
} // namespace portablehttp
