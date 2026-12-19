#include "care.h"
#include <cstdio>
#include <cassert>
#include <random>
#include <type_traits>
#include <string>

int main() {
 static_assert(std::is_trivially_copyable<care::Save>::value,"NVS");
 static_assert(std::is_standard_layout<care::Save>::value,"NVS-layout");
 care::Save& s=care::data;
 care::init();
 assert(care::valid(s));
 assert(s.count==6 && s.stored==0 && s.oxygen==92 && !s.aerator && sizeof s==1104);
 const int init[]={0,4,3,2,8,7};
 for(int i=0;i<s.count;i++)assert(s.tank[i].species==init[i]);
 assert(!care::add(1,1,""));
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
 assert(!care::add(14,1,"")&&!care::add(0,10,"")&&!care::add(0,-1,"")&&!care::add(-1,0,""));
 for(int i=0;i<14;i++)for(int j=0;j<10;j++){
   assert(care::add(i,j,"测试"));
   assert(care::valid(s)&&care::release(s.tank[0].id));
 }
 for(int i=0;i<12;i++){assert(care::add(i,2,""));assert(care::store(s.tank[0].id));}
 assert(care::add(13,0,nullptr)&&!care::store(s.tank[0].id));
 assert(care::release(s.box[4].id)&&care::store(s.tank[0].id)&&s.count==0);
 for(int i=0;i<6;i++)assert(care::retrieve(s.box[0].id));
 assert(!care::retrieve(s.box[0].id)&&care::valid(s));
 care::Save t=s;
 t.version=0;assert(!care::valid(t));
 t=s;t.count=7;assert(!care::valid(t));
 t=s;t.stored=-1;assert(!care::valid(t));
 t=s;t.tank[0].name[32]='X';assert(!care::valid(t));
 t=s;t.tank[0].id=t.box[0].id;assert(!care::valid(t));
 t=s;t.tank[0].id=0;assert(!care::valid(t));
 t=s;t.tank[0].id=t.nextId;assert(!care::valid(t));
 t=s;t.tank[0].xp=100;assert(!care::valid(t));
 t=s;t.tank[0].level=0;assert(!care::valid(t));
 t=s;t.tank[0].color=-1;assert(!care::valid(t));
 t=s;t.tank[0].species=14;assert(!care::valid(t));
 t=s;t.tank[0].rewardWait=11;assert(!care::valid(t));
 t=s;t.tank[0].hunger=-1;assert(!care::valid(t));
 t=s;t.oxygen=101;assert(!care::valid(t));
 t=s;memset(&t.aerator,0xac,1);assert(!care::valid(t));
 care::init();s.nextId=0xffffffffU;assert(care::release(3)&&care::add(8,8,""));
 assert(s.nextId==3 && care::valid(s));
 std::mt19937 r(236);
 for(int i=0;i<1000000;i++){
   int index=int(r()%14);
   uint32_t id=0;
   if(s.count && (r()%2 || !s.stored))id=s.tank[r()%s.count].id;
   else if(s.stored)id=s.box[r()%s.stored].id;
   switch(r()%11){
    case 0:care::store(id);break;
    case 1:care::retrieve(id);break;
    case 2:care::release(id);break;
    case 3:care::rename(id,"🐠🌊");break;
    case 4:case 5:care::add(index,int(r()%10),"");break;
    case 6:care::step(float(r()%500));break;
    case 7:care::meal(int(r()%9)-1);break;
    case 8:care::react(id);break;
    case 9:s.aerator=!s.aerator;break;
    case 10:care::step(.016f);break;
   }
   assert(care::valid(s));
 }
 printf("OK size %zu all 140 variants + 1,000,000 random operations\n",sizeof(s));
}
