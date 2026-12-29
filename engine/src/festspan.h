#pragma once
// 一张节日图只需按顺序记录非透明区间。尺寸不符、区间过多或内存不足时用原绘制路径。
struct FestivalSpans {
    struct Run {uint16_t pos,len;};
    Run runs[512];
    unsigned cachedId,n;
    static_assert(W*H<=65535,"festival pixel offset");
    bool draw(unsigned id,const uint16_t *image,bool faded){
        if(id!=cachedId){
            n=0;cachedId=id;
            for(unsigned i=0;i<W*H;){
                if(image[i]==0xf81f){i++;continue;}
                const unsigned first=i;
                while(i<W*H&&image[i]!=0xf81f)++i;
                if(n==512){n=513;return false;}
                runs[n++]={uint16_t(first),uint16_t(i-first)};
            }
        }
        if(n>512)return false;
        for(unsigned i=0;i<n;i++){
            const auto run=runs[i];
            uint16_t *out=canvas+run.pos;
            auto *in=image+run.pos;
            if(faded){
                for(unsigned j=0;j<run.len;j++)out[j]=mix565(out[j],in[j],125);
            }else if(run.len<10){
                for(unsigned j=0;j<run.len;j++)out[j]=in[j];
            }else memcpy(out,in,2*run.len);
        }
        return true;
    }
};
