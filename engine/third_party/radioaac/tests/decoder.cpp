// MSVC /std:c++14 或 g++ -std=c++11。只测试帧检查、转换、容量和异常路径。
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include "../mock.h"

int main() {
    using namespace radioaac_mock;
    radioaac::Decoder d{};
    uint8_t adts[] = {0xff,0xf1,0x50,0x80,0x01,0x9f,0xfc,0,0,0,0,0};
    unsigned hz = 0;
    for (unsigned n=0; n<7; ++n) assert(!radioaac::inspect(adts,n,hz));
    assert(radioaac::inspect(adts,7,hz) == sizeof(adts) && hz == 44100);
    const unsigned expected[] = {0,0,0,48000,44100,32000,24000,22050,16000,12000,11025,8000,0,0,0,0};
    for (unsigned i=0; i<16; ++i) {
        adts[2] = uint8_t(0x40u | (i<<2));
        const auto bytes = radioaac::inspect(adts,7,hz);
        assert(expected[i] ? (bytes == sizeof(adts) && hz == expected[i]) : !bytes);
    }
    adts[2] = 0x50;
    for (unsigned i=0; i<8; ++i) {
        adts[2] = uint8_t(0x50u | (i>>2));
        adts[3] = uint8_t(i<<6);
        assert(bool(radioaac::inspect(adts,7,hz)) == (i==1 || i==2));
    }
    adts[2] = 0x50;
    adts[3] = 0x80;
    adts[1] = 0xf8;
    assert(radioaac::inspect(adts,7,hz)==sizeof(adts)); // MPEG-2 CRC
    adts[5] = 0x3f;
    assert(!radioaac::inspect(adts,7,hz)); // CRC 已占满 9 字节
    adts[5] = 0x9f;
    adts[1] = 0xf1;
    int16_t samples[1026] = {};
    samples[0] = -23;
    samples[1025] = 91;
    auto decode = [&](){return d.decode(adts,sizeof(adts),samples+1,1024,hz);};
    assert(decode()==-1 && !count);
    mode=FailOpen;
    assert(!d.begin() && !count && !d.pcm);
    for(unsigned iteration=0;iteration<100;++iteration){
        mode=Channels;
        assert(d.begin() && d.begin() && count==1);
        assert(d.decode(adts,11,samples+1,1024,hz)==-1);
        assert(d.decode(adts,12,samples+1,1023,hz)==-1);
        assert(d.decode(nullptr,0,samples+1,1024,hz)==-1);
        adts[6] |= 1;
        assert(decode()==-1); // 多个 raw_data_block
        adts[6] = 0xfc;
        adts[2] = 0x10;
        assert(decode()==-1); // 非 LC
        adts[2] = 0x50;
        assert(decode()==1024 && hz==44100 && samples[1]==-32768 && samples[2]==32767 && samples[3]==5000);
        adts[3] = 0x40;
        assert(decode()==1024 && samples[2]==-32768 && samples[5]==12000);
        adts[3] = 0x80;
        mode=Warmup;
        assert(decode()==0);
        const Mode errors[]={FailDecode,Oversize,ShortRead,OtherRate,TooManyChannels};
        samples[2] = 17;
        for(auto error:errors){
            mode=error;
            assert(decode()==-1 && samples[2]==17);
        }
        mode=Silent;
        assert(decode()==1024 && samples[2]==0);
        assert(samples[0]==-23 && samples[1025]==91);
        d.end();
        d.end();
        assert(!count && !d.pcm && !d.handle);
    }
}
