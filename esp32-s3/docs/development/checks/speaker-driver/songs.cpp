// 直接运行固件的两段整数合成和 I²S 插值，不依赖声卡或实机。
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "speakerdriver.h"
#include "soundsynth.h"
using namespace boxChime;
namespace driver=speakerDriver::detail;
static unsigned frames,peak;
static double power;
static FILE *sink;
static int i2s_write(int,const void *data,size_t bytes,size_t *written,int){
    assert(bytes==2048);
    for(unsigned i=0;i<bytes/8;++i){
        int s=sampleQ23(data,i);
        if(sink){
            // 导出格式仍为 16 位单声道，仅在写文件时量化。
            int v=s<0?-((-s+128)/256):(s+128)/256;
            int16_t pcm=int16_t(v>32767?32767:v);
            assert(fwrite(&pcm,sizeof(pcm),1,sink)==1);
        }
        unsigned mag=s<0?-s:s;
        if(mag>peak)peak=mag;
        power+=double(s)*s/65536.;
        ++frames;
    }
    *written=bytes;
    return ESP_OK;
}
template<unsigned N>
static void verifyScore(const Note (&notes)[N],uint8_t id){
    assert(!notes[N-1].key&&notes[N-1].at*tick(id)+tail==size(id));
    for(unsigned i=0;i+1<N;i++){
        const auto &n=notes[i];
        assert(n.at<notes[i+1].at&&n.key>=48&&n.key<48+sizeof(phaseStep)/4);
        assert(strike(n.key,0,2000,id==9,false)==0&&strike(n.key,2000+tail,2000,id==9,false)==0);
        double hz=phaseStep[n.key-48]*16000./4294967296.;
        assert(fabs(hz-440*pow(2.,(int(n.key)-69)/12.))<.001);
    }
}
int main(int argc,char **argv){
    verifyScore(bells,9);verifyScore(sleigh,9);
    verifyScore(birthday,10);verifyScore(musicBox,10);
    for(uint8_t id=9;id<=10;++id){
        assert(!sample(&id,0)&&!sample(&id,size(id)-1));
        frames=peak=0;power=0;
        if(argc==3){sink=fopen(argv[id-8],"wb");assert(sink);}
        driver::Request request={&id,size(id),0,100,sample,size(id)};
        driver::current=request;
        assert(driver::stream(request));
        if(sink)fclose(sink);
        assert(frames==(1+(size(id)+21+127)/128+6)*256);
        printf("id=%u time=%.3f peak=%u rms=%.2f dBFS\n",id,double(size(id))/16000,(peak+128)/256,10*log10(power/(frames*32768.*32768.)));
        assert(peak<32000*256&&peak>5000*256&&power/frames>1000*1000);
    }
}
