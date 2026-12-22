#pragma once
// 仅由同步 HTTP 工作线程访问。单个基准帧即可服务多台浏览器。
// 客户端落后、设备重启或另一台手机插队时发送完整帧，绝不引用错误基准。
namespace boxdelta {
constexpr int pixels=W*H;
static uint16_t *base,*out;
static uint32_t sequence;
inline esp_err_t send(httpd_req_t *r,const uint16_t *frame){
    bool hadBase=out!=nullptr;
    if(!out){
        out=(uint16_t*)ps_malloc((pixels+4)*2);
        base=(uint16_t*)ps_malloc(pixels*2);
        if(!out||!base){free(base);free(out);base=out=nullptr;return httpd_resp_send_500(r);}
        sequence=esp_random()|1;
    }
    uint32_t ref=strtoul(r->uri+14,nullptr,10);
    uint32_t prefix[]={sequence+1,ref};
    if(!prefix[0])prefix[0]=1;
    int n=4;
    if(hadBase&&ref&&ref==sequence){
        int x=0;
        while(x<pixels){
            const int first=x;
            while(x<pixels&&base[x]==frame[x])++x;
            if(x==pixels)break;
            const int begin=x;
            // 连续 3 个未变化的像素才值得切断，短间隔直接复制。
            while(x<pixels&&x-begin<32767){
                if(x+2<pixels&&base[x]==frame[x]&&base[x+1]==frame[x+1]&&base[x+2]==frame[x+2])break;
                ++x;
            }
            if(n+2+x-begin>=pixels+4){ref=0;break;}
            out[n++]=uint16_t(begin-first);out[n++]=uint16_t(x-begin);
            memcpy(out+n,frame+begin,2*(x-begin));n+=x-begin;
        }
    }else ref=0;
    if(!ref){
        prefix[1]=0;n=pixels+4;memcpy(out+4,frame,pixels*2);
    }
    memcpy(out,prefix,sizeof(prefix));
    sequence=prefix[0];memcpy(base,frame,pixels*2);
    return httpd_resp_send(r,(const char*)out,n*2);
}
}
