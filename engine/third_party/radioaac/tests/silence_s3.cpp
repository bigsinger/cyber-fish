// 只在单独的 ESP32-S3 测试工程中编译并手动调用，不链接进电台固件。
// mono 由调用方提供 1024 个采样点。调用期间不能有其他解码器实例。
#include "../radioaac.h"

extern "C" int radioaac_test_silence(int16_t *mono, unsigned *peakBytes) {
    if (!mono || !peakBytes || radioaac::Decoder::heapBytes()) return -1;
    *peakBytes = 0;
    const unsigned rates[] = {48000,44100,32000,24000,22050,16000,12000,11025,8000};
    // AAC-LC 的静音数据块，分别用单声道和双声道 ADTS 包装。
    uint8_t one[] = {0xff,0xf1,0x50,0x40,0x01,0x7f,0xfc,0x01,0x18,0x20,0x07};
    uint8_t two[] = {0xff,0xf1,0x50,0x80,0x01,0xbf,0xfc,0x21,0x10,0x04,0x60,0x8c,0x1c};
    for (unsigned i=0; i<sizeof(rates)/sizeof(*rates); ++i) {
        for (unsigned channel=1; channel<=2; ++channel) {
            uint8_t *frame = channel==1 ? one : two;
            const unsigned bytes = channel==1 ? sizeof(one) : sizeof(two);
            frame[2] = uint8_t(0x40u | ((i+3)<<2));
            radioaac::Decoder codec{};
            if (!codec.begin()) return -2;
            int status = 0;
            for (unsigned k=0; k<8 && !status; ++k) {
                unsigned hz = 0;
                memset(mono, 0x5a, 1024*sizeof(*mono));
                if (codec.decode(frame, bytes, mono, 1024, hz)!=1024 || hz!=rates[i]) {
                    status = -3;
                    break;
                }
                for (unsigned j=0; j<1024; ++j) {
                    if (mono[j]) { status = -4; break; }
                }
                const unsigned heap = codec.heapBytes();
                if (heap > *peakBytes) *peakBytes = heap;
            }
            codec.end();
            if (codec.heapBytes()) return -5;
            if (status) return status;
        }
    }
    return 0;
}
