// 由 portable.py 发送每一版资源和独立的期望像素，桌面测试不访问设备。
#include "../../../tools/portable/rows.h"
#include <cassert>
#include <cstdio>
#include <vector>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif

int main() {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
#endif
    fsr::Stripe reader;
    for (int test=0; test<3; ++test) {
        uint8_t header[4], out[720];
        assert(fread(header,1,4,stdin)==4);
        std::vector<uint8_t> data(fsr::u32(header));
        assert(fread(data.data(),1,data.size(),stdin)==data.size());
        const auto *p=data.data();
        const size_t len=data.size();
        assert(len>24 && fsr::u32(p+4)==(test==0?108:10));
        assert(!reader.row(p,7,0,0,0,out,sizeof out));
        assert(!reader.row(p,len,999,0,0,out,sizeof out));
        for (unsigned id=0;id<fsr::u32(p+4);++id) {
            unsigned w=test ? (id<4?240:128) : (id<9?120:32);
            unsigned h=test ? (id<4?240:80) : (id<9?120:19);
            unsigned variants=test || id<9 ? 1 : 10;
            assert(!reader.row(p,len,id,variants,0,out,sizeof out));
            assert(!reader.row(p,len,id,0,h,out,sizeof out));
            assert(!reader.row(p,len,id,0,0,out,w*3-1));
            for(unsigned v=0;v<variants;++v) {
                std::vector<uint8_t> raw(w*h*3);
                assert(fread(raw.data(),1,raw.size(),stdin)==raw.size());
                for(unsigned step=0;step<2*h;++step) {
                    unsigned y=step<h?step:2*h-1-step;
                    assert(reader.row(p,len,id,v,y,out,sizeof out)==w);
                    assert(!memcmp(raw.data()+w*y*3,out,w*3));
                }
            }
        }
        if(test==1) {
            assert(fsr::u32(p)==0x32525346);
            // 截断首个索引表，或令首条指令向块外回溯，都应拒绝。
            uint32_t table=fsr::u32(p+20);
            assert(!reader.row(p,table+7,0,0,0,out,sizeof out));
            data[fsr::u32(p+table)]=32;
            assert(!reader.row(p,len,0,0,0,out,sizeof out));
        }
    }
    assert(getchar()==EOF);
    printf("C++ 两种格式正序、倒序及越界检查通过。主机 Stripe 大小 %u B\n", unsigned(sizeof(reader)));
}
