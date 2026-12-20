// 从公开构建的固件代码导出说明页示例，不连接设备，不使用任何个人留言。
#include "swim.h"
#include <cstdio>
#include <cstdlib>
static uint16_t front[W*H], backing[W*H], neon[W*H];
static uint16_t atlas[themes::byteCount/2];
static notes::Book memory;

int main(int argc,char**argv){
    if(argc!=3)return 1;
    auto in=fopen(argv[1],"rb");
    if(!in||fread(atlas,sizeof(atlas),1,in)!=1)return 2;
    fclose(in);
    themes::assets=atlas;
    auto out=fopen(argv[2],"wb");
    if(!out)return 3;
    care::init();
    pond::init(backing,420,neon);
    pond::autoPlay=false;
    notes::init(&memory,notes::defaults(),237,0);
    const int scenes[]={24,25,27}, looks[]={5,6,8}, ids[]={0,2,0};
    for(int shot=0;shot<3;++shot){
        pond::setScene(scenes[shot]);pond::style=looks[shot];pond::fade=1;
        if(shot==2){
            widgets::select(widgets::Clock,1);
            widgets::select(widgets::Weather,0);
            widgets::select(widgets::Calendar,2);
            ascii::timeOfDay=8*3600+730;
            widgets::date=620;widgets::weekday=6;
            widgets::reading.temp=23;widgets::reading.code=2;
        }
        // 三个短片的间隔为展示而缩短，使用相同的手动播放及排版函数。
        notes::config.direction=shot==0?1:shot==1?3:0;
        notes::play(shot+1,ids[shot],0,false);
        for(unsigned t=0;t<notes::book->card.durationMs+400;t+=80){
            notes::tick(t,false);
            pond::frame(front,.08f);
            if(fwrite(front,sizeof(front),1,out)!=1)return 4;
        }
    }
    return fclose(out)!=0;
}
