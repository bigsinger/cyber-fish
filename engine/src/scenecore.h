#pragma once
#include <math.h>

// SCN3 只在切换或安装时解析一次。逐帧处理固定长度的整型记录，Lua 不接触帧缓冲。
namespace scene3 {
struct Player {
    uint8_t *program=nullptr;
    uint16_t *atlas=nullptr;
    const packages::SceneInfo *info=nullptr;
    unsigned fault=0;
    uint32_t ms=0,second=0,lastSave=0;
    int vars[12]={};
#ifdef CYBER_SCENE_LUA
    Script script;
#endif
    void release(){
#ifdef CYBER_SCENE_LUA
        script.close();
#endif
        free(program);program=nullptr;
        free(atlas);atlas=nullptr;
        memset(vars,0,sizeof(vars));info=nullptr;fault=0;ms=second=lastSave=0;
    }
    int emit(unsigned event,int x,int y){
        if(!program||!info||fault==2)return -1;
        int feedback=-1;
        const uint8_t *r=program+info->offset()+info->sprites*30;
        for(unsigned i=0;i<info->rules;i++,r+=8){
            if(r[0]!=event||(r[1]!=255&&(vars[r[1]]<r[2]||vars[r[1]]>r[3]))||
               (r[7]<100&&esp_random()%100>=r[7]))continue;
            int &v=vars[r[4]];
            if(!r[5])v=r[6];
            if(r[5]==1){v+=r[6];if(v>255)v=255;}
            if(r[5]==2){v-=r[6];if(v<0)v=0;}
            if(r[5]==3)v=esp_random()%(unsigned(r[6])+1);
        }
#ifdef CYBER_SCENE_LUA
        if(info->script.bytes&&!fault&&!script.run(event,x,y,int(ms/1000),vars,&feedback)){
            script.close();fault=1;
        }
#endif
        return feedback;
    }
    void advance(unsigned dt){
        ms+=dt;
        if(ms/1000!=second){second=ms/1000;emit(8,120,120);}
    }
    // 只对裁切后可见的像素做透明判定。atlas 固定 512 像素行距，坐标已在上传时检查。
    void sprites(uint16_t *dst,unsigned mask,unsigned bg,unsigned style,int op,unsigned elapsed,unsigned duration)const{
        if(!program||!atlas||!info||fault==2)return;
        const uint8_t *p=program+info->offset();
        using packages::u16;
        for(unsigned i=0;i<info->sprites;++i,p+=30){
            if((p[13]!=255&&!(mask&(1u<<p[13])))||
               (p[14]!=255&&(vars[p[14]]<p[15]||vars[p[14]]>p[16]))||
               (p[17]!=255&&(op!=p[17]||elapsed>=duration))||
               (p[18]&&!(p[18]&(1u<<bg)))||(p[19]&&!(p[19]&(1u<<style))))continue;
            const unsigned age=p[17]==255?ms:elapsed;
            int x=int16_t(u16(p+8)),y=int16_t(u16(p+10));
            const unsigned motion=p[20];
            float phase=p[21]*(1.f/256.f);
            if(motion){
                const unsigned cycle=u16(p+26);
                float f=float(age%cycle)/cycle+phase;
                if(f>=1)f-=1;
                const float rad=f*6.28318530718f;
                if(motion==5)f=float(elapsed)/duration;
                const float fx=(motion==1||motion==4)?sinf(rad):f;
                const float fy=(motion==1||motion==3)?cosf(rad):f;
                x+=int(lroundf(int16_t(u16(p+22))*fx));
                y+=int(lroundf(int16_t(u16(p+24))*fy));
            }
            const int w=u16(p+4),h=u16(p+6);
            if(x>=240||y>=240||x+w<=0||y+h<=0)continue;
            int frame=0;
            if(p[12]>1){
                unsigned interval=u16(p+28);
                frame=((age/interval)+unsigned(float(age%interval)/interval+phase*p[12]))%p[12];
            }
            const int left=x<0?-x:0,right=x+w>240?240-x:w;
            const int top=y<0?-y:0,bottom=y+h>240?240-y:h;
            const uint16_t *tile=atlas+u16(p+2)*512+u16(p)+frame*w;
            for(int j=top;j<bottom;j++){
                const uint16_t *s=tile+j*512+left;
                uint16_t *d=dst+(y+j)*240+(x+left);
                for(int k=left;k<right;k++,d++,s++)if(*s!=0xf81f)*d=*s;
            }
        }
    }
};
} // namespace scene3
