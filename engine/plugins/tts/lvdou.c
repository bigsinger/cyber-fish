/* CyberBox 中文语音插件 · C11 移植自 di404/lvdou-tts 2f427a5。
 * 推理代码遵循 MIT（见 LICENSE.lvdou），模型仅限非商业用途。
 * 所有可变状态由宿主按次分配。插件没有静态可写区、系统符号或 I²S 依赖。 */
#include "../../src/ttsabi.h"
#ifdef TTS_TEST
#include "lvdata.h"
#endif
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
extern const uint8_t lv_weights[89163];
extern const uint16_t lv_zh[0x5200];
enum { SR=12000,HOP=128,SUB=64,WIN=256,N=512,BINS=257,
       MAX_T=1500,MAX_L=222,D=64,H=128,DP=32,K=88 };
#define PI 3.14159265359f
typedef struct {
    uint8_t *p,*end;
    const TtsHost *api;
} Work;
static void *take(Work *w,int n){
    const int bytes=(4*n+15)&~15;
    if(bytes<0||bytes>w->end-w->p)return NULL;
    uint8_t *out=w->p;
    w->p+=bytes;
    return out;
}
typedef struct {uint16_t p,n;} Bit;
typedef struct {const uint8_t *ptr;uint32_t range,code;} Dec;
static unsigned octet(Dec *d){return d->ptr<lv_weights+sizeof(lv_weights)?*d->ptr++:0;}
static int bit(Dec *d,Bit *c){
    int p=c&&c->n?c->p:32768;
    uint32_t limit=(d->range>>16)*p;
    int r=d->code>=limit;
    if(r){d->range-=limit;d->code-=limit;}else d->range=limit;
    while(d->range<(1u<<24)){d->range<<=8;d->code=(d->code<<8)|octet(d);}
    if(c){
        int s=c->n+2;
        p+=r?-(p/s):(65536-p)/s;
        c->p=p<64?64:p>65472?65472:p;
        if(c->n<254)c->n++;
    }
    return r;
}
static int integer(Dec *d,Bit *c,int q){
    if(!bit(d,c))return 0;
    int neg=bit(d,c+1),m=1;
    if(q<=15){while(m<q&&bit(d,c+2+m))m++;}
    else {
        int k=0;while(k<8&&bit(d,c+2+k))k++;
        while(k-->0)m=m*2+bit(d,NULL);
    }
    return neg?-m:m;
}
typedef struct {float *dw,*w1,*w2,*g,*b,*b1;} Block;
typedef struct {
    float *ph,*tone,*brk,*prev,*dur,*db,*in,*pos,*pitch,*pb,*dpos,*out,*ob,*phase,*nmod;
    Block block[10];
} Model;
static float *tensor(Dec *d,Work *w,int rows,int cols,int bits){
    Bit ci[18]={0},cs[18]={0};
    float *p=take(w,rows*cols);
    if(!p)return NULL;
    int e=-40,q=(1<<(bits-1))-1;
    for(int r=0;r<rows;r++){
        e+=integer(d,cs,255);
        float scale=w->api->exp32(e*.08664339757f);
        for(int i=0;i<cols;i++)p[r*cols+i]=scale*integer(d,ci,q);
    }
    return p;
}
static bool load(Model *m,Work *w){
    Dec d={lv_weights+16,UINT32_MAX,0};
    for(int i=0;i<4;i++)d.code=d.code*256+octet(&d);
#define WEIGHT(name,r,c,b) if(!(m->name=tensor(&d,w,r,c,b)))return false
    WEIGHT(ph,67,D,5); WEIGHT(tone,6,D,6); WEIGHT(brk,6,D,6); WEIGHT(prev,6,D,6);
    WEIGHT(dur,1,D,8); WEIGHT(db,1,1,8); WEIGHT(in,DP,D,5); WEIGHT(pos,DP,4,6);
    WEIGHT(pitch,1,DP,8); WEIGHT(pb,1,1,8); WEIGHT(dpos,D,5,6); WEIGHT(out,K,D,6); WEIGHT(ob,1,K,8);
    for(int i=0;i<10;i++){
        int n=i==3||i==4?DP:D,h=2*n;
        WEIGHT(block[i].dw,n,i<3?5:7,5); WEIGHT(block[i].w1,h,n,5); WEIGHT(block[i].w2,n,h,5);
        WEIGHT(block[i].g,1,n,8); WEIGHT(block[i].b,1,n,8); WEIGHT(block[i].b1,1,h,8);
        if(!w->api->checkpoint())return false;
    }
    WEIGHT(phase,1,16,8); WEIGHT(nmod,1,2,8);
#undef WEIGHT
    return true;
}
static inline float dot(const float *a,const float *b,int n){
    float u=0,v=0,w=0,x=0;int i=0;
    for(;i+4<=n;i+=4){u+=a[i]*b[i];v+=a[i+1]*b[i+1];w+=a[i+2]*b[i+2];x+=a[i+3]*b[i+3];}
    for(;i<n;i++)u+=a[i]*b[i];
    return (u+v)+(w+x);
}
static bool conv(Work *w,const Block *b,float *x,int length,int d,int k,int dilation,float *tmp){
    for(int t=0;t<length;t++){
        float *y=tmp+t*d;
        for(int c=0;c<d;c++)y[c]=0;
        for(int j=0;j<k;j++){
            int s=t+(j-k/2)*dilation;
            if(s>=0&&s<length)for(int c=0;c<d;c++)y[c]+=b->dw[c*k+j]*x[s*d+c];
        }
        float n=1.0f/w->api->sqrt32(dot(y,y,d)/d+1e-5f);
        for(int c=0;c<d;c++)y[c]=y[c]*n*b->g[c]+b->b[c];
    }
    // 权重逐行复用，避免对每帧重新从 PSRAM 遍历完整矩阵。
    float hidden[8*H];
    for(int s=0;s<length;s+=8){
        if(!w->api->checkpoint())return false;
        int batch=length-s<8?length-s:8;
        for(int j=0;j<2*d;j++)for(int i=0;i<batch;i++){
            float v=dot(b->w1+j*d,tmp+(s+i)*d,d)+b->b1[j];
            hidden[i*H+j]=v>0?v:0;
        }
        for(int c=0;c<d;c++)for(int i=0;i<batch;i++)
            x[(s+i)*d+c]+=dot(b->w2+c*(2*d),hidden+i*H,2*d);
    }
    return true;
}
// 拼音表按汉字码位索引。低 5 位声母，接着 7 位韵母和 3 位声调。
typedef struct {int n;uint8_t id[MAX_L],tone[MAX_L],brk[MAX_L];} Tokens;
static int next(const unsigned char **pp){
    const unsigned char *p=*pp;
    int c=*p++;
    if(c>=128){
        int n=c>=240?3:c>=224?2:1;
        c&=127>>(n+1);
        while(n--){if((*p&192)!=128){*pp=p;return 0;}c=(c<<6)|(*p++&63);}
    }
    *pp=p;return c;
}
static int push(Tokens *a,int id,int tone,int brk){
    if(a->n>=MAX_L)return 0;
    a->id[a->n]=id;a->tone[a->n]=tone;a->brk[a->n++]=brk;return 1;
}
static int parse(Tokens *a,const unsigned char *s){
    int start=1,question=0,prev=0;
    static const uint16_t num[]={0x96f6,0x4e00,0x4e8c,0x4e09,0x56db,0x4e94,0x516d,0x4e03,0x516b,0x4e5d};
    a->n=0;push(a,1,0,5);
    while(*s){
        int c=next(&s);
        const unsigned char *ahead=s;
        int after=*s?next(&ahead):0;
        if(c>=0xff10&&c<=0xff19)c-=0xfee0;
        if(c>='0'&&c<='9')c=num[c-'0'];
        if(c==':'||c==0xff1a)c=0x70b9;
        if(c==0x4e50&&prev==0x97f3)c=0x6708; // 音乐
        if(c==0x91cd&&(after==0x65b0||after==0x590d||after==0x5e86))c=0x866b;
        if(c==0x884c&&prev==0x94f6)c=0x822a;
        if(c==0x957f&&(after==0x5927||after==0x8f88))c=0x6da8;
        int code=c>=0x4e00&&c<=0x9fff?lv_zh[c-0x4e00]:0;
        if(!code){
            if(c=='?'||c==0xff1f)question=6;
            if(c=='!'||c==0xff01)question=7;
            if(a->n>1&&a->id[a->n-1]!=5){
                for(int i=start;i<a->n;i++)a->brk[i]=3;
                if(!push(a,5,0,3))return 0;
            }
            continue;
        }
        int ini=code&31,fin=(code>>5)&127,tone=code>>12;
        if(c==0x7684||c==0x4e86||c==0x5b50||c==0x5417||c==0x5427)tone=5;
        if(tone==3&&a->tone[a->n-1]==3)for(int i=start;i<a->n;i++)a->tone[i]=2;
        start=a->n;
        if(ini&&!push(a,ini,tone,5))return 0;
        if(!push(a,fin,tone,5))return 0;
        prev=c;question=0;
    }
    if(a->n<2)return 0;
    if(a->id[a->n-1]==5)a->n--;
    for(int i=start;i<a->n;i++)a->brk[i]=4;
    if(question&&!push(a,question,0,4))return 0;
    return push(a,2,0,4);
}
// 编解码器只保留一层的临时张量。声学网络沿用原始 10.67 ms 的步距。
static int network(Work *w,Model *m,Tokens *a,float **pitch,float **env){
    int n=a->n;
    float *x=take(w,n*D),*tm=take(w,n*D);
    if(!tm)return 0;
    for(int i=0;i<n;i++)for(int j=0;j<D;j++)x[i*D+j]=m->ph[a->id[i]*D+j]+m->tone[a->tone[i]*D+j]+
        m->brk[a->brk[i]*D+j]+m->prev[(i?a->brk[i-1]:4)*D+j];
    for(int l=0;l<3;l++)if(!conv(w,m->block+l,x,n,D,5,l+1,tm))return 0;
    int duration[MAX_L],total=0;
    float acc=0;
    for(int i=0;i<n;i++){
        float f=(w->api->exp32(dot(m->dur,x+i*D,D)+m->db[0])-1)*.95f;
        acc+=f>1?f:1;
        if(acc>MAX_T)return 0;
        int e=(int)(acc+.5f);
        duration[i]=e-total;total=e;
    }
    float *f0=take(w,total),*spec=take(w,total*K);
    float *pos=take(w,total*5),*y=take(w,total*D),*tmp=take(w,total*D);
    if(!tmp)return 0;
    *pitch=f0;*env=spec;
    int t=0;
    for(int i=0;i<n;i++){
        int len=duration[i];
        float l=w->api->log32(1.0f+len)*.25f;
        for(int j=0;j<len;j++,t++){
            float *p=pos+t*5;
            int e=j<len-1-j?j:len-1-j;
            p[0]=(j+.5f)/len;p[1]=1-p[0];p[2]=l;p[3]=(e>8?8:e)*.125f;
            for(int k=0;k<DP;k++)y[t*DP+k]=dot(m->in+k*D,x+i*D,D)+dot(m->pos+k*4,p,4);
        }
    }
    for(int l=0;l<2;l++)if(!conv(w,m->block+3+l,y,total,DP,7,1<<l,tmp))return 0;
    for(t=0;t<total;t++){
        float h=dot(m->pitch,y+t*DP,DP)+m->pb[0];
        f0[t]=220*w->api->exp32(h);pos[t*5+4]=2*h;
    }
    t=0;
    for(int i=0;i<n;i++)for(int j=0;j<duration[i];j++,t++)
        for(int k=0;k<D;k++)y[t*D+k]=x[i*D+k]+dot(m->dpos+k*5,pos+t*5,5);
    for(int l=0;l<5;l++)if(!conv(w,m->block+5+l,y,total,D,7,1<<(l%3),tmp))return 0;
    for(t=0;t<total;t++){
        if(!(t%16)&&!w->api->checkpoint())return 0;
        for(int k=0;k<K;k++)spec[t*K+k]=dot(m->out+k*D,y+t*D,D)+m->ob[k];
    }
    w->p=(uint8_t*)pos;
    return total;
}
typedef struct {float sine[N+1];uint16_t rev[N];} FFT;
static inline float wave(const FFT *f,float cycles){
    float pos=cycles*N;int i=(int)pos;i-=(pos<i);
    float x=pos-i;
    unsigned j=i&(N-1);
    return f->sine[j]+x*(f->sine[j+1]-f->sine[j]);
}
static void fft(const FFT *f,float *re,float *im){
    for(int i=0;i<N;i++){
        int j=f->rev[i];
        if(j>i){float a=re[i];re[i]=re[j];re[j]=a;a=im[i];im[i]=im[j];im[j]=a;}
    }
    for(int l=1,st=N/2;l<N;l*=2,st/=2)
        for(int i=0;i<N;i+=l*2)for(int k=0;k<l;k++){
            float wr=f->sine[k*st+N/4],wi=-f->sine[k*st];int a=i+k,b=a+l;
            float xr=re[b]*wr-im[b]*wi,xi=re[b]*wi+im[b]*wr;
            re[b]=re[a]-xr;im[b]=im[a]-xi;re[a]+=xr;im[a]+=xi;
        }
}
static void interp(const TtsHost *api,int n,int *idx,float *w){
    // 仍取原模型 24 kHz 的梅尔频带，只合成 6 kHz 以下的部分。
    float hz[64];
    for(int i=0;i<n;i++)hz[i]=700*(api->exp32(api->log32(1.0f+12000.f/700)*i/(n-1))-1);
    for(int b=0,j=1;b<BINS;b++){
        float f=(float)b*SR/N;
        while(j<n-1&&hz[j]<=f)j++;
        idx[b]=j-1;
        w[b]=(f-hz[j-1])/(hz[j]-hz[j-1]);
    }
}
static float noise(uint32_t *s){
    uint32_t x=*s;x^=x<<13;x^=x>>17;x^=x<<5;*s=x;
    return ((int)(x&255)+(int)((x>>8)&255)+(int)((x>>16)&255)+(int)(x>>24)-510)*.006765875f;
}
static inline float clamp(float v){return v<-14?-14:v>6?6:v;}
static int vocode(Work *w,const Model *m,const float *f0,const float *env,int T,int16_t *dst){
    const TtsHost *api=w->api;
    FFT *f=take(w,sizeof(FFT)/4);
    float *re=take(w,N),*im=take(w,N),*xr=take(w,N),*xi=take(w,N);
    float *lh=take(w,BINS),*ln=take(w,BINS),*wh=take(w,BINS),*wn=take(w,BINS);
    int *ih=take(w,BINS),*in=take(w,BINS);
    float *gp=take(w,BINS),*win=take(w,WIN),*pul=take(w,WIN),*noi=take(w,WIN),*out=take(w,N);
    if(!out)return 0;
    for(int i=0;i<=N;i++)f->sine[i]=api->sin32(2*PI*i/N);
    for(int i=0;i<N;i++){
        int r=0;for(int bit=0;bit<9;bit++)r|=((i>>bit)&1)<<(8-bit);
        f->rev[i]=r;
        out[i]=0;
    }
    for(int i=0;i<WIN;i++){
        win[i]=.25f-.25f*wave(f,.25f+(float)i/WIN);
        pul[i]=noi[i]=0;
    }
    interp(api,64,ih,wh);interp(api,24,in,wn);
    for(int b=0;b<BINS;b++){
        float s=0;
        for(int q=1;q<=16;q++)s+=m->phase[q-1]*wave(f,q*b/(2.f*N))/(1+.25f*q);
        gp[b]=s;
    }
    float depth=.9f/(1+api->exp32(-m->nmod[0])),off=m->nmod[1]/(2*PI),ph=0;
    int size=T*HOP,generated=0;
    uint32_t seed=0x9e3779b9u;
    for(int z=0;z<=2*T;z++){
        if(!(z&3)&&!api->checkpoint())return 0;
        const int begin=z*SUB-HOP;
        while(generated<begin+WIN&&generated<size){
            int t=generated/HOP,j=generated%WIN;
            float a=f0[t],b=t+1<T?f0[t+1]:a,hz=a+(b-a)*(generated%HOP)/HOP;
            if(hz<40)hz=40;
            if(hz>650)hz=650;
            float h=.48f*SR/hz,d=ph>.5f?ph-1:ph,s=2*wave(f,.5f*d);
            int nh=(int)h;
            float dk=(s<.0001f&&s>-.0001f)?nh:wave(f,(nh+.5f)*d)/s-.5f;
            pul[j]=(dk+(h-nh)*wave(f,.25f+(nh+1)*d))*api->sqrt32(2/h);
            noi[j]=noise(&seed)*(1+depth*wave(f,ph+off+.25f));
            ph+=hz/SR;ph-=(int)ph;generated++;
        }
        float fr[K];
        int a=z?(z-1)/2:0,b=z/2<T?z/2:T-1;
        for(int i=0;i<K;i++)fr[i]=.5f*(env[a*K+i]+env[b*K+i]);
        for(int k=0;k<BINS;k++){
            lh[k]=fr[ih[k]]*(1-wh[k])+fr[ih[k]+1]*wh[k];
            ln[k]=fr[64+in[k]]*(1-wn[k])+fr[65+in[k]]*wn[k];
        }
        for(int i=0;i<N;i++){
            int j=begin+i,k=i<BINS?i:N-i;
            re[i]=lh[k]/N;im[i]=ln[k]/N;
            xr[i]=i<WIN&&j>=0&&j<size?pul[j%WIN]*win[i]:0;
            xi[i]=i<WIN&&j>=0&&j<size?noi[j%WIN]*win[i]:0;
        }
        fft(f,re,im);
        for(int k=1;k<N/2;k++){re[k]*=2;im[k]*=2;re[N-k]=im[N-k]=0;}
        fft(f,re,im);
        fft(f,xr,xi);
        // 利用共轭对称性原位合并两个实信号，倒谱给出最小相位。
        for(int k=0;k<BINS;k++){
            int q=(N-k)&(N-1);
            float phh=(.5f*(im[k]-im[q])+gp[k])/(2*PI),pn=-.5f*(re[k]-re[q])/(2*PI);
            float ar=.5f*(xr[k]+xr[q]),ai=.5f*(xi[k]-xi[q]),br=.5f*(xi[k]+xi[q]),bi=-.5f*(xr[k]-xr[q]);
            float gh=api->exp32(clamp(lh[k])),gn=api->exp32(clamp(ln[k]));
            float hr=gh*wave(f,phh+.25f),hi=gh*wave(f,phh),nr=gn*wave(f,pn+.25f),ni=gn*wave(f,pn);
            float real=ar*hr-ai*hi+br*nr-bi*ni,imag=ar*hi+ai*hr+br*ni+bi*nr;
            if(q==k)imag=0;
            re[k]=re[q]=real/N;im[k]=-imag/N;im[q]=imag/N;
        }
        fft(f,re,im);
        for(int i=0;i<N;i++)out[(begin+i)&(N-1)]+=re[i];
        for(int i=0;i<(z==2*T?HOP:SUB);i++){
            int j=begin+i,k=j&(N-1);
            float v=out[k]*32768.f;
            if(j>=0&&j<size)dst[j]=v>32767?32767:v< -32767?-32767:(int16_t)v;
            out[k]=0;
        }
    }
    return size;
}
static int render(const TtsHost *host,const char *text,void *mem,uint32_t bytes,int16_t *pcm,uint32_t capacity){
    Work w={(uint8_t*)mem,(uint8_t*)mem+bytes,host};
    Model *m=take(&w,(sizeof(Model)+3)/4);
    Tokens *a=take(&w,(sizeof(Tokens)+3)/4);
    if(!a||!parse(a,(const unsigned char*)text)||!load(m,&w))return 0;
    float *f0,*env;
    int n=network(&w,m,a,&f0,&env);
    if(!n||n*HOP>capacity)return 0;
    return vocode(&w,m,f0,env,n,pcm);
}
#ifdef __XTENSA__
__attribute__((used,section(".provider")))
#endif
const TtsProvider provider={CB_TTS_TAG,SR,2424832,MAX_T*HOP,render,"绿豆 · 普通话"};

#ifdef __XTENSA__
// 独立链接时用到的编译器运行时原语。
void *memset(void *p,int v,size_t n){
    volatile unsigned char *q=p;
    while(n--)*q++=v;
    return p;
}
#endif
