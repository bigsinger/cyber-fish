#include "care.h"
#include <cstdio>
#include <cassert>
#include <random>
#include <type_traits>
#include <string>

// Synthesize a version-1 ESP32 save independently from the current struct.
// Offsets are deliberately fixed so a field reorder cannot also change the test.
static void restoreLegacy() {
    static_assert(sizeof(care::SaveV1)==1104 && sizeof(care::Pet)==60,"legacy layout");
    uint8_t bytes[1104]={};
    auto word=[&](int offset,uint32_t value) {
        for(int i=0;i<4;++i) bytes[offset+i]=uint8_t(value>>(8*i));
    };
    word(0,0x43415201U);
    word(4,33); // nextId
    // A full old record, including species 14–17 and non-default progression.
    for(int k=0;k<18;++k) {
        const int base=8+60*k;
        word(base,k+7); word(base+4,k); word(base+8,k%10);
        word(base+12,4); word(base+16,13); word(base+20,60+k);
        memcpy(bytes+base+24,"🐠",5);
        bytes[base+57]=3;
    }
    word(1088,6); word(1092,12); word(1096,68); bytes[1100]=1;
    care::init();
    auto& s=care::data;
    care::SaveV1 legacy;
    memcpy(&legacy,bytes,sizeof(legacy));
    const auto initial=s;
    auto bad=legacy;
    bad.version=care::format;
    assert(!care::migrate(bad,s));
    bad=legacy; bad.count=7;
    assert(!care::migrate(bad,s));
    bad=legacy; bad.stored=13;
    assert(!care::migrate(bad,s));
    bad=legacy; bad.box[11].id=legacy.tank[0].id;
    assert(!care::migrate(bad,s));
    bad=legacy; bad.box[11].name[32]='x';
    assert(!care::migrate(bad,s));
    assert(!memcmp(&s,&initial,sizeof(s)));
    assert(care::migrate(legacy,s));
    assert(!memcmp(bytes,&legacy,sizeof(legacy)));
    assert(care::valid(s) && s.count==6 && s.stored==12 && s.nextId==33);
    assert(!s.tank[6].id && !s.tank[8].id && !s.box[12].id && !s.box[19].id);
    assert(s.oxygen==68 && s.aerator);
    for(int k=0;k<18;++k) {
        const auto& p=k<6?s.tank[k]:s.box[k-6];
        assert(p.id==uint32_t(k+7) && p.species==k && p.color==k%10);
        assert(p.level==4 && p.xp==13 && p.hunger==60+k && p.rewardWait==3);
        assert(!strcmp(p.name,"🐠"));
    }
    assert(!care::admit(7,18,0,"") && s.count==6);
    for(int i=0;i<3;i++)assert(care::add(19-i,i,"新伙伴"));
    assert(s.count==9 && s.nextId==36);
    const auto full=s;
    // Bad input must not move a resident or change the next ID.
    assert(!care::admit(7,20,0,"") && !care::admit(7,14,10,""));
    assert(!care::admit(13,14,1,"") && !care::admit(7,14,1,"123456789"));
    assert(!memcmp(&full,&s,sizeof(s)));
    assert(care::admit(7,18,9,"小丑鱼"));
    assert(s.count==9 && s.stored==13 && s.nextId==37 && care::valid(s));
    assert(care::boxSlot(7)==12 && !memcmp(&s.box[12],bytes+8,60));
    assert(care::slot(36)==8 && s.tank[8].species==18 && !strcmp(s.tank[8].name,"小丑鱼"));
    assert(care::release(36) && care::retrieve(7) && !memcmp(&s.tank[8],bytes+8,60));
    puts("OK V1 6/12 -> V2 9/20, corrupt records rejected, old IDs/names/progress intact");
}

int main() {
 static_assert(care::speciesCount==20 && care::colorCount==10,"update variant coverage");
 restoreLegacy();
 static_assert(std::is_trivially_copyable<care::Save>::value,"NVS");
 static_assert(std::is_standard_layout<care::Save>::value,"NVS-layout");
 care::Save& s=care::data;
 care::init();
 assert(care::valid(s));
 assert(s.count==6 && s.stored==0 && s.oxygen==92 && !s.aerator && sizeof s==1764);
 const int init[]={0,4,3,2,8,7};
 for(int i=0;i<s.count;i++)assert(s.tank[i].species==init[i]);
 static_assert(care::tankLimit==9 && care::boxLimit==20,"update capacity tests");
 assert(care::add(1,1,"") && care::add(1,1,"") && care::add(1,1,""));
 assert(!care::add(1,1,""));
 assert(care::release(7) && care::release(8) && care::release(9));
 assert(!care::release(0));
 assert(!care::retrieve(0));
 assert(!care::store(0));
 care::step(6); assert(s.oxygen==91 && s.tank[0].hunger==41);
 care::step(600); assert(s.oxygen==20 && s.tank[0].hunger==100);
 s.aerator=true;care::step(10);assert(s.oxygen==60);
 care::step(10);assert(s.oxygen==100);
 for(int i=0;i<6;i++)care::meal(0);
 assert(s.tank[0].level==2 && s.tank[0].xp==0 && s.tank[0].hunger==64);
 assert(care::react(1) && care::react(1) && s.tank[0].xp==1);
 care::step(9); assert(care::react(1) && s.tank[0].xp==1);
 care::step(1); assert(care::react(1) && s.tank[0].xp==2);
 assert(care::rename(1,"一二三四五六七八"));
 assert(!care::rename(1,"一二三四五六七八九"));
 assert(care::rename(1,"🐠🐠🐠🐠🐠🐠🐠🐠"));
 assert(!care::rename(1,"🐠🐠🐠🐠🐠🐠🐠🐠a"));
 assert(!care::rename(1,"x\x80"));
 assert(!care::rename(1,"\xc2"));
 assert(!care::rename(1,"\xc0\xaf"));
 assert(!care::rename(1,"\xe0\x80\xaf"));
 assert(!care::rename(1,"\xed\xa0\x80"));
 assert(!care::rename(1,"\xf4\x90\x80\x80"));
 assert(!care::rename(1,"a\x01"));
 assert(!care::rename(1,"\n"));
 assert(care::rename(1,"\xc3\xa9🐠龙"));
 assert(care::rename(1,s.tank[0].name));
 assert(!strcmp(s.tank[0].name,"\xc3\xa9🐠龙"));
 assert(care::valid(s));
 care::Pet saved=s.tank[0];
 assert(care::store(1) && !care::store(1) && !care::react(1));
 care::step(250);
 assert(care::retrieve(1) && !care::retrieve(1));
 assert(care::slot(1)==5 && !memcmp(&s.tank[5],&saved,sizeof saved));
 assert(care::rename(1,nullptr) && !*s.tank[5].name);
 assert(care::release(1) && !care::release(1));
 for(int i=0;i<6;i++)care::meal(-1);
 for(int i=0;i<500;i++)care::meal(0);
 assert(s.tank[0].hunger==0 && s.tank[0].level==10 && s.tank[0].xp==0);
 while(s.count)assert(care::release(s.tank[0].id));
 assert(!care::add(20,1,"")&&!care::add(0,10,"")&&!care::add(0,-1,"")&&!care::add(-1,0,""));
 for(int i=0;i<care::speciesCount;i++)for(int j=0;j<care::colorCount;j++){
   assert(care::add(i,j,"测试"));
   const auto p=s.tank[0];
   assert(p.species==i && p.color==j && care::store(p.id) && care::valid(s));
   assert(care::retrieve(p.id) && !memcmp(&p,&s.tank[0],sizeof(p)));
   assert(care::valid(s)&&care::release(p.id));
 }
 for(int i=0;i<20;i++){assert(care::add(i,2,"仓库"));assert(care::store(s.tank[0].id));}
 for(int i=11;i<20;i++) assert(care::add(i,0,nullptr));
 assert(care::valid(s) && s.count==9 && s.stored==20);
 assert(care::rename(s.box[19].id,"🐠🐠🐠🐠🐠🐠🐠🐠"));
 assert(care::rename(s.tank[8].id,"最后一位"));
 assert(!care::add(19,0,""));
 const auto full=s;
 assert(!care::admit(s.tank[0].id,19,5,"") && !memcmp(&full,&s,sizeof(s)));
 while(s.count>1) assert(care::release(s.tank[1].id));
 assert(!care::store(s.tank[0].id));
 assert(care::release(s.box[4].id)&&care::store(s.tank[0].id)&&s.count==0);
 for(int i=0;i<9;i++)assert(care::retrieve(s.box[s.stored-1].id));
 assert(!care::retrieve(s.box[0].id)&&care::valid(s));
 care::Save t=s;
 t.version=0;assert(!care::valid(t));
 t=s;t.count=10;assert(!care::valid(t));
 t=s;t.stored=21;assert(!care::valid(t));
 t=s;t.stored=-1;assert(!care::valid(t));
 t=s;t.tank[0].name[32]='X';assert(!care::valid(t));
 t=s;t.tank[0].id=t.box[0].id;assert(!care::valid(t));
 t=s;t.tank[0].id=0;assert(!care::valid(t));
 t=s;t.tank[0].id=t.nextId;assert(!care::valid(t));
 t=s;t.tank[0].xp=100;assert(!care::valid(t));
 t=s;t.tank[0].level=0;assert(!care::valid(t));
 t=s;t.tank[0].color=-1;assert(!care::valid(t));
 t=s;t.tank[0].species=20;assert(!care::valid(t));
 t=s;t.box[0].species=20;assert(!care::valid(t));
 t=s;t.box[0].species=-1;assert(!care::valid(t));
 t=s;t.tank[0].rewardWait=11;assert(!care::valid(t));
 t=s;t.tank[0].hunger=-1;assert(!care::valid(t));
 t=s;t.oxygen=101;assert(!care::valid(t));
 t=s;memset(&t.aerator,0xac,1);assert(!care::valid(t));
 care::init();s.nextId=0xffffffffU;assert(care::release(3)&&care::add(8,8,""));
 assert(s.nextId==3 && care::valid(s));
 std::mt19937 r(236);
 for(int i=0;i<1000000;i++){
   int index=int(r()%care::speciesCount);
   uint32_t id=0;
   if(s.count && (r()%2 || !s.stored))id=s.tank[r()%s.count].id;
   else if(s.stored)id=s.box[r()%s.stored].id;
   switch(r()%12){
    case 0:care::store(id);break;
    case 1:care::retrieve(id);break;
    case 2:care::release(id);break;
    case 3:care::rename(id,"🐠🌊");break;
    case 4:case 5:care::add(index,int(r()%10),"");break;
    case 6:care::step(float(r()%500));break;
    case 7:care::meal(int(r()%(care::tankLimit+2))-1);break;
    case 8:care::react(id);break;
    case 9:s.aerator=!s.aerator;break;
    case 10:care::step(.016f);break;
    case 11:care::admit(id,index,int(r()%10),"新伙伴");break;
   }
   assert(care::valid(s));
 }
 printf("OK size %zu all 200 variants + 1,000,000 random operations\n",sizeof(s));
}
