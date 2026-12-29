#pragma once
// 圣诞树和三种蛋糕按图集原尺寸显示。只存每行的可见区间，不持有图集指针。
// 位置、点击动画、底图、星图透明度都可逐帧变化。换图后可复用同一只读图号。
struct DecorRuns {
    struct Run {uint8_t x,stop;};
    Run runs[448];
    uint16_t first[185];
    bool index(const uint16_t *src,int w,int h){
        int n=0;
        for(int j=0;j<h;++j){
            first[j]=n;
            for(int i=0;i<w;){
                if(src[j*w+i]==0xf81f){++i;continue;}
                if(n==int(sizeof(runs)/sizeof(runs[0])))return false;
                int start=i++;
                while(i<w&&src[j*w+i]!=0xf81f)++i;
                runs[n++]={uint8_t(start),uint8_t(i)};
            }
        }
        first[h]=n;
        return true;
    }
    static bool paint(unsigned id,const uint16_t *src,int left,int top,int w,int h,int alpha){
        if((id!=38&&(id<144||id>146))||w>184||h>184)return false;
        const int x0=max(0,-left),x1=min(w,W-left);
        const int y0=max(0,-top),y1=min(h,H-top);
        if(x0>=x1||y0>=y1)return true;
        static DecorRuns *tables[4];
        auto &map=tables[id==38?0:id-143];
        if(!map){
            auto *q=static_cast<DecorRuns*>(ps_malloc(sizeof(DecorRuns)));
            if(!q)return false;
            if(!q->index(src,w,h)){free(q);return false;}
            map=q;
        }
        auto rows=[&](int begin,int end){
            for(int y=begin;y<end;++y){
                for(int r=map->first[y];r<map->first[y+1];++r){
                    int x=max(int(map->runs[r].x),x0),stop=min(int(map->runs[r].stop),x1);
                    if(stop<=x)continue;
                    auto *out=canvas+(top+y)*W+(left+x);
                    auto *from=src+y*w+x;
                    if(alpha==255)memcpy(out,from,(stop-x)*sizeof(uint16_t));
                    else for(int i=0;i<stop-x;++i)out[i]=mix565(out[i],from[i],alpha);
                }
            }
        };
#if defined(__XTENSA__) && defined(CONFIG_IDF_TARGET_ESP32S3)
        // 星空使用半透明点缀。只在有较多混色行时唤醒原有的鱼群绘制线程。
        if(alpha!=255&&y1-y0>=80)fishbody::bands::run(rows,y0,y1);
        else
#endif
        rows(y0,y1);
        return true;
    }
};
