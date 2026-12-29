#pragma once
// 固件和预览的场景解析器共用。由调用方在 packages 命名空间内引入。
struct File {uint32_t pos,bytes;};
inline uint16_t u16(const uint8_t *p){return p[0]|(p[1]<<8);}
inline uint32_t u32(const uint8_t *p){return u16(p)|(uint32_t(u16(p+2))<<16);}
// 仅接受短、扁平的 UTF-8 清单。无递归、转义、可执行代码或外部路径。
struct Reader {
    const uint8_t *p,*end;
    void ws(){while(p<end&&(*p==' '||*p=='\n'||*p=='\r'||*p=='\t'))++p;}
    bool take(char c){ws();if(p==end||*p!=c)return false;++p;return true;}
    bool str(char *out,unsigned size){
        if(!take('"'))return false;
        const auto *begin=p;
        while(p<end&&*p!='"'){
            if(*p<32||*p=='\\'||*p=='<'||*p=='>'||*p==127)return false;
            if(*p<128){++p;continue;}
            unsigned lead=*p++,n=lead<224?1:lead<240?2:3;
            if(lead<194||lead>244||unsigned(end-p)<n||(lead==224&&*p<160)||
               (lead==237&&*p>=160)||(lead==240&&*p<144)||(lead==244&&*p>=144))return false;
            while(n--)if((*p++&192)!=128)return false;
        }
        const unsigned len=p-begin;
        if(p==end||!len||len>=size)return false;
        memcpy(out,begin,len);out[len]=0;++p;return true;
    }
    bool number(uint32_t &v){
        ws();v=0;auto *start=p;
        while(p<end&&*p>='0'&&*p<='9'){
            if(p-start>=8)return false;
            v=v*10+*p++-'0';
        }
        return p!=start&&(p-start==1||*start!='0');
    }
};
