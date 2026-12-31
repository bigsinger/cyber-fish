#pragma once
#include <atomic>
#include <stdint.h>
#include <string.h>

// 一位浏览器生产者、一个电台消费任务。HTTP 已去掉分块编码，传入纯 MP3。
// SPSC 的序号允许丢失应答后重发，消费结束前不复用块。只在转送时分配。
namespace boxRadio {
struct Feed {
    static constexpr unsigned capacity=4, limit=16384;
    struct Block {unsigned length;bool reset;uint8_t bytes[limit];};
    enum Result {Accepted,Full,Stale};
    const unsigned session;
    std::atomic<unsigned> put{0},taken{0};
    bool sealed=false;
    Block queue[capacity];
    explicit Feed(unsigned id):session(id){}
    Result append(unsigned id,unsigned sequence,const void *data,unsigned bytes,bool reset=false){
        if(!id||id!=session||bytes>limit)return Stale;
        const unsigned i=put.load();
        if(i&&sequence==i-1)return Accepted;
        if(sealed||sequence!=i)return Stale;
        if(i-taken.load()>=capacity)return Full;
        auto &b=queue[i%capacity];
        if(bytes)memcpy(b.bytes,data,bytes);
        else sealed=true;
        b.length=bytes;b.reset=reset;
        put.store(i+1);
        return Accepted;
    }
    const Block *front()const{
        const unsigned n=taken.load();
        return n==put.load()?nullptr:queue+n%capacity;
    }
    void pop(){taken.fetch_add(1);}
};
}
