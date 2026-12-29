#pragma once
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include "moduleapi.h"

namespace playabi {
#include "playhash.h"
#include "viewhash.h"

inline bool digest(const uint8_t *p,unsigned size,uint8_t out[32]){
    return mbedtls_sha256_ret(p,size,out,0)==0;
}
inline bool pictureModule(const uint8_t *p,unsigned size,unsigned mode){
    uint8_t hash[32];
    return mode&&mode<9&&size&&size<=98304&&digest(p,size,hash)&&!memcmp(hash,viewHash[mode],32);
}
struct Header {
    uint32_t magic;
    uint16_t abi,mode;
    uint32_t entry,text,data,total,count,packed;
};
static_assert(sizeof(Header)==32,"CBM1");
constexpr unsigned maxCode=24576,maxData=8192;
inline bool authenticate(const uint8_t *p,unsigned size,unsigned mode,Header &h){
    if(mode>=9||size<sizeof(h)+73||size>(mode?35000u:57545u))return false;
    memcpy(&h,p,sizeof(h));
    if(h.magic!=0x314d4243||h.abi!=1||h.mode!=mode||!h.packed||h.packed>(mode?34000u:57344u)||
       h.text>(mode?maxCode:49152u)||h.total>maxData||h.data>h.total||h.entry>=h.text||
       ((h.text|h.entry|h.data)&3)||!h.count||h.count>(mode?256u:1024u)||
       sizeof(h)+h.packed+96+73!=size)return false;
    uint8_t hash[32];
    if(!digest(p,size,hash))return false;
    // 出厂文件摘要也覆盖签名和全部地址表。后续同 ABI 的新模块必须由该发行者签名。
    if(!memcmp(hash,approved[mode],32))return true;
    const auto *sig=p+size-73;
    unsigned n=p[size-1];
    if(!n||n>72||!digest(p,size-73,hash))return false;
    for(unsigned i=n;i<72;++i)if(sig[i])return false;
    mbedtls_pk_context key;
    mbedtls_pk_init(&key);
    bool ok=mbedtls_pk_parse_public_key(&key,publisher,sizeof(publisher))==0&&
            mbedtls_pk_verify(&key,MBEDTLS_MD_SHA256,hash,32,sig,n)==0;
    mbedtls_pk_free(&key);
    return ok;
}
// 签名覆盖压缩流、解压数据与最终绘图程序的摘要，后两者也由浏览器独立复核。
inline bool matchesView(const uint8_t *play,unsigned size,const uint8_t *view,unsigned length){
    uint8_t hash[32];
    return size>=169&&length&&length<=98304&&digest(view,length,hash)&&!memcmp(hash,play+size-169,32);
}
inline bool matchesMenu(const uint8_t *play,unsigned size,const uint8_t *menu,unsigned length){
    uint8_t hash[32];
    return size>=169&&length&&length<=8192&&digest(menu,length,hash)&&!memcmp(hash,play+size-137,32);
}
} // playabi
