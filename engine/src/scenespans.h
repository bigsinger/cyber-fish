#pragma once
// 仅动画线程访问。复杂场景把稀疏图集中的不透明段顺序排放，避免逐行跨 1024 字节读 PSRAM。
// 裁切、细小粒子、内存不足时使用相同配色的通用绘制路径。
struct SpanCache {
    const uint8_t *base=nullptr;
    uint16_t *data=nullptr;
    struct Strip { unsigned words; uint16_t first,alias; };
    static constexpr unsigned maxWords=320*1024;
    void reset(){
        free(data);data=nullptr;base=nullptr;
    }
    // 记录为 y:x、长度、像素。末尾 0xffff 不会与 240×240 内的合法坐标重合。
    static unsigned scan(const uint16_t *tile,unsigned w,unsigned h,unsigned frames,
                         unsigned *offsets=nullptr,uint16_t *out=nullptr){
        unsigned used=0;
        for(unsigned k=0;k<frames;k++,tile+=w){
            if(out)offsets[k]=used;
            for(unsigned y=0;y<h;y++){
                const auto *row=tile+y*512;
                unsigned x=0;
                while(x<w){
                    while(x<w&&row[x]==0xf81f)++x;
                    if(x==w)break;
                    unsigned start=x++;
                    while(x<w&&row[x]!=0xf81f)++x;
                    if(out){
                        out[used]=uint16_t((y<<8)+start);
                        out[used+1]=uint16_t(x-start);
                        memcpy(out+used+2,row+start,(x-start)*2);
                    }
                    used+=2+x-start;
                }
            }
            if(out)out[used]=0xffff;
            ++used;
        }
        return used;
    }
    static void *allocate(unsigned bytes){
#ifdef CONFIG_IDF_TARGET_ESP32S3
        return ps_malloc(bytes);
#else
        return malloc(bytes);
#endif
    }
    void prepare(const uint8_t *p,const uint16_t *atlas,const packages::SceneInfo &info){
        using packages::u16;
        reset();
        if(!info.fxCount)return;
        const unsigned count=info.sprites;
        unsigned area=0;
        for(unsigned i=0;i<count;i++)area+=u16(p+30*i+4)*u16(p+30*i+6);
        if(area<60000)return;
        auto *strips=static_cast<Strip*>(allocate(count*sizeof(Strip)));
        if(!strips)return;
        unsigned words=0,entries=count,inspected=0;
        for(unsigned i=0;i<count;i++){
            const auto *s=p+30*i;
            auto &v=strips[i];
            v={0,0,uint16_t(i)};
            unsigned w=u16(s+4),h=u16(s+6),frames=s[12];
            if(w*h<512)continue;
            for(unsigned j=0;j<i;j++)if(!memcmp(s,p+j*30,8)&&s[12]==p[j*30+12]&&s[13]==p[j*30+13]){
                v=strips[j];break;
            }
            if(v.alias!=i||inspected+w*h*frames>maxWords)continue;
            inspected+=w*h*frames;
            unsigned need=scan(atlas+u16(s)+u16(s+2)*512,w,h,frames);
            if(need+words>maxWords)continue;
            v.words=need;v.first=uint16_t(entries);
            entries+=frames;words+=need;
        }
        if(words)data=static_cast<uint16_t*>(allocate(entries*sizeof(unsigned)+words*2));
        if(data){
            auto *idx=reinterpret_cast<unsigned*>(data);
            unsigned pos=entries*2;
            for(unsigned i=0;i<count;i++){
                const auto &v=strips[i];
                idx[i]=v.first;
                if(v.first&&v.alias==i){
                    const auto *s=p+i*30;
                    scan(atlas+u16(s)+u16(s+2)*512,u16(s+4),u16(s+6),s[12],idx+v.first,data+pos);
                    for(unsigned f=0;f<s[12];f++)idx[v.first+f]+=pos;
                    pos+=v.words;
                }
            }
            base=p;
        }
        free(strips);
    }
    // 帧偏移的高字节保存配色号。换色时只对当前帧的不透明段重新取色，
    // 始终从只读图集取原色，避免多次换色后累积偏差。日常逐帧复用原来的复制循环。
    static_assert(maxWords+2*160*(1+16)<(1u<<24),"span offset overflow");
    template<bool Fade>
    inline bool draw(const uint8_t *p,int frame,uint16_t *dst,int alpha,const uint16_t *atlas,
                     unsigned variant)const{
        auto *idx=reinterpret_cast<unsigned*>(data);
        unsigned k=idx[(p-base)/30];
        if(!k)return false;
        auto &entry=idx[k+frame];
        auto *s=data+(entry&0xffffffu);
        if((entry>>24)!=variant){
            using packages::u16;
            const auto *tile=atlas+u16(p)+u16(p+2)*512+frame*u16(p+4);
            for(auto *row=s;*row!=0xffff;row+=2+row[1]){
                const auto *src=tile+(row[0]>>8)*512+(row[0]&255);
                for(unsigned i=0;i<row[1];++i)row[i+2]=elementink::tint(src[i],variant);
            }
            entry=(entry&0xffffffu)|(variant<<24);
        }
        while(*s!=0xffff){
            unsigned at=s[0],n=s[1];
            auto *d=dst+(at>>8)*240+(at&255);
            s+=2;
            if(Fade&&alpha!=255){
                for(unsigned i=0;i<n;i++)d[i]=fx::blend565(d[i],s[i],alpha);
            }else{
                unsigned i=0;
                for(;i+3<n;i+=4){d[i]=s[i];d[i+1]=s[i+1];d[i+2]=s[i+2];d[i+3]=s[i+3];}
                for(;i<n;i++)d[i]=s[i];
            }
            s+=n;
        }
        return true;
    }
};
static SpanCache spans;
