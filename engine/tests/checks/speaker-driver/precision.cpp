// 模拟 I²S 输出，对齐原采样点并排除边界淡变。预置音与生日合成音分别统计。
#undef NDEBUG
#include <stdio.h>
#include <assert.h>
#include <math.h>
#include "speakerdriver.h"
#include "sounddata.h"
#include "soundsynth.h"
namespace audio=speakerDriver;
static unsigned at=0,n,peak,checked=0;
static double power,err,maxdev;
static uint8_t id;
static unsigned mult=0;
static int preset(const uint8_t*data,uint32_t i){return reinterpret_cast<const int16_t*>(data)[i];}
static int i2s_write(int,const void *data,size_t bytes,size_t *written,int){
  for(unsigned i=0;i<bytes/8;i++,at++){
    const int raw=sampleQ23(data,i);
    assert(abs(raw)<8388607);
    if(abs(raw)>peak)peak=abs(raw);
    constexpr unsigned first=audio::detail::outFrames+audio::detail::Interpolator::delay;
    if(at<first||((at-first)%2))continue;
    unsigned j=(at-first)/2;
    if(j<audio::detail::attack||j+audio::detail::frames>=n)continue;
    double source = id<soundArt::count?soundArt::data[soundArt::clips[id].offset+j]:boxChime::sample(&id,j);
    double ideal=source*mult/100.;
    double s=raw/256.;
    power+=ideal*ideal;err+=(ideal-s)*(ideal-s);
    if(fabs(ideal-s)>maxdev)maxdev=fabs(ideal-s);
    checked++;
  }
  *written=bytes;
  return ESP_OK;
}
int main(){
  int levels[]={6,25,100};
  for(const auto level:levels){
    mult=level;
    err=power=maxdev=peak=checked=0;
    for(id=0;id<11;id++){
      if(id==9)continue; // 旧编号留空，不能把 9 当作合成音。
      bool music=id==10;
      at=0;
      n=music?boxChime::size(id):soundArt::clips[id].frames;
      auto src=music?&id:reinterpret_cast<const uint8_t*>(soundArt::data+soundArt::clips[id].offset);
      audio::detail::Request req={src,n,0,uint8_t(mult),music?boxChime::sample:preset,n};
      audio::detail::current=req;
      assert(audio::detail::stream(req));
      if(id>=8){
        assert(checked&&power>0&&(mult==6?maxdev<0.062:err==0));
        printf("Volume=%u%% id=%u peak=%.5f max dev=%.6f RMSerr=%.8f snr=%.2f dB checks=%u\n",mult,id,peak/256.,maxdev,sqrt(err/checked),err>0?10*log10(power/err):HUGE_VAL,checked);
        err=power=maxdev=peak=checked=0;
      }
    }
  }
}
