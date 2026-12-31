#undef NDEBUG
#include <cassert>
#include <cstring>
#include "../../plugins/radio/feed.h"

int main(){
    using boxRadio::Feed;
    Feed fifo(0x92345678u);
    const unsigned id=fifo.session;
    unsigned char b[Feed::limit]={};
    assert(!fifo.front());
    assert(fifo.append(0,0,b,1)==Feed::Stale);
    assert(fifo.append(id-1,0,b,1)==Feed::Stale);
    assert(fifo.append(id,1,b,1)==Feed::Stale);
    assert(fifo.append(id,0,b,sizeof(b)+1)==Feed::Stale);
    for(unsigned i=0;i<Feed::capacity;++i){
        b[0]=b[sizeof(b)-1]=i;
        assert(fifo.append(id,i,b,sizeof(b),i==2)==Feed::Accepted);
        assert(fifo.append(id,i,b,1)==Feed::Accepted); // 丢回执重发不覆盖首包
    }
    assert(fifo.append(id,Feed::capacity,b,1)==Feed::Full);
    for(unsigned i=0;i<Feed::capacity;++i){
        auto *r=fifo.front();
        assert(r&&r->length==sizeof(b)&&r->reset==(i==2));
        assert(r->bytes[0]==i&&r->bytes[r->length-1]==i);
        fifo.pop();
    }
    for(unsigned i=Feed::capacity;i<1000;++i){
        assert(fifo.append(id,i,b,1)==Feed::Accepted);
        assert(fifo.front()->length==1);
        fifo.pop();
    }
    assert(fifo.append(id,1000,nullptr,0)==Feed::Accepted);
    assert(fifo.front()&&!fifo.front()->length);
    fifo.pop();
    assert(fifo.append(id,1000,nullptr,0)==Feed::Accepted);
    assert(!fifo.front()&&fifo.append(id,1001,b,1)==Feed::Stale);
}
