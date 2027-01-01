#pragma once
#include <stdint.h>
#include <string.h>

// 稳定的设备毫秒时钟。每秒输出一次，历史各级都累计原始分子、分母，
// 只有交给曲线时才四舍五入，防止平均值再平均放大短暂采样的权重。
namespace boxPresence {
struct HistoryPoint {
    int8_t value;       // -1 没有测量；0..100 平滑扰动分
    uint8_t mark;       // 0 平稳，1 短时波动，2 已确认扰动，优先级取最大
};
struct WeightedLevel {
    uint32_t total=0,valid=0;
    uint8_t mark=0;
    void add(const WeightedLevel &part){
        total+=part.total;valid+=part.valid;
        if(part.mark>mark)mark=part.mark;
    }
    HistoryPoint point()const{
        if(!valid)return {-1,0};
        return {int8_t((total+valid/2)/valid),mark};
    }
};

template<unsigned N> struct HistoryRing {
    static constexpr unsigned length=N;
    HistoryPoint cells[N];
    unsigned next=0,used=0;
    // 一段真实数据后可能有很长的断采。直接跳过整段，不能为断网补零。
    void append(const WeightedLevel &sum,unsigned count){
        if(count>N){next=used=0;return;}
        cells[next]=sum.point();
        unsigned pos=(next+1)%N;
        if(count>1){
            unsigned missing=count-1,n=missing<N-pos?missing:N-pos;
            memset(cells+pos,0xff,n*sizeof(HistoryPoint));
            if(n<missing)memset(cells,0xff,(missing-n)*sizeof(HistoryPoint));
        }
        next=(next+count)%N;
        used=used+count>N?N:used+count;
    }
    // 取从左至右的一小段快照。当前未满的历史格只含已完成的秒样本。
    void copy(HistoryPoint *out,unsigned first,unsigned n,const WeightedLevel *partial=nullptr)const{
        unsigned tail=N-(partial?1u:0u);
        for(unsigned i=first;i<first+n;i++){
            if(i==tail){out[i]=partial->point();continue;}
            unsigned age=tail-i;
            HistoryPoint p=age<=used?cells[(next+N-age)%N]:HistoryPoint{-1,0};
            out[i]=p.value<0?HistoryPoint{-1,0}:p;
        }
    }
};

struct History {
    HistoryRing<60> seconds;
    static constexpr unsigned hourStep=3,dayStep=60;
    static constexpr unsigned hourCount=3600/hourStep,dayCount=86400/dayStep;
    HistoryRing<hourCount> hour;
    HistoryRing<dayCount> day;
    WeightedLevel current,three,minute;
    uint32_t at=0,revision=0;
    unsigned subMs=0,position=0,remaining=0;
    uint8_t value=0;
    // 每分钟只入环一次。累计原始有效时长和分数，长时间断采批量推进空格。
    void finish(unsigned count){
        const unsigned groups=(position%hourStep+count)/hourStep;
        const unsigned minutes=(position+count)/dayStep;
        seconds.append(current,count);three.add(current);current={};
        if(groups){hour.append(three,groups);minute.add(three);three={};}
        if(minutes){day.append(minute,minutes);minute={};}
        position=(position+count)%dayStep;
        ++revision;
    }
    // 从测量时刻前向积分，下一次真实比较会替换上一次的值。保持时间
    // 有上限；采样中断只保留已覆盖的有效毫秒，标志只记真实触发的那一秒。
    void advance(uint32_t now){
        unsigned dt=now-at;at=now;
        while(dt&&remaining){
            unsigned n=dt<remaining?dt:remaining;
            if(n>1000-subMs)n=1000-subMs;
            current.total+=n*value;current.valid+=n;
            remaining-=n;dt-=n;subMs+=n;
            if(subMs==1000){finish(1);subMs=0;}
        }
        // 分开求整秒，避免 millis 在长暂停后的加法溢出。
        subMs+=dt%1000;
        unsigned count=dt/1000+subMs/1000;
        subMs%=1000;
        if(count)finish(count);
    }
    void observe(uint32_t now,uint8_t score,uint8_t mark,unsigned validMs){
        advance(now);
        value=score;remaining=validMs;
        if(mark>current.mark)current.mark=mark;
    }
    void gap(uint32_t now){
        advance(now);
        remaining=0;
    }
    void copy(bool daily,HistoryPoint *out,unsigned first,unsigned n)const{
        if(daily){
            WeightedLevel partial=minute;
            partial.add(three);
            day.copy(out,first,n,position?&partial:nullptr);
        }else hour.copy(out,first,n,position%hourStep?&three:nullptr);
    }
};
} // namespace boxPresence
