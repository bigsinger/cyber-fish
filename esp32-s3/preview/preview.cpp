// Host preview. Build this file as C++14 or later, then run from the project:
//   preview.exe movie.raw art/themes.bin
//   preview.exe --test art/themes.bin
// Raw output is RGB565LE, 240x240, 24 fps. Each take uses the device's actual
// simulation, feeding logic, renderer and nine fish styles with a fixed seed.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "../src/swim.h"

namespace demo {
constexpr int fps=24;
constexpr float dt=1.f/fps;
static uint16_t front[W*H], backing[W*H], neon[W*H];
static uint16_t atlas[themes::byteCount/sizeof(uint16_t)];
struct Cast {
    int seconds, scene, style;
    uint32_t seed;
    int species[6], color[6];
};
// The sequence moves from the planted river to pixel reefs, cartoon pets,
// the ice grotto and temple, then to the neon skyline and classic ASCII tank.
static const Cast takes[]={
    { 7, 0,0,0xc15ba4e4, { 0, 4,3,2, 1, 7}, {0,0,0,0,0,0}},
    { 6, 7,2,0x250b301c, { 0, 1,5,3, 6,10}, {0,1,5,2,1,6}},
    { 7,11,3,0x88bd73b7, { 3, 8,7,2,11,13}, {0,4,3,2,1,5}},
    { 9,14,0,0x68aea2ab, { 0, 3,4,8, 2, 9}, {0,0,0,0,0,0}},
    { 6,18,0,0x916586ab, {11, 4,5,8,12, 6}, {0,0,0,0,0,0}},
    { 9, 3,1,0x7d2964fb, { 0, 4,7,2, 8,11}, {0,1,3,7,4,2}},
    { 9,19,4,0x79435f94, {0,4,1,2,3,8}, {0,0,0,0,0,4}}
};
static void openTake(const Cast& shot){
    care::init();
    care::data.count=0;
    for(int i=0;i<6;i++)care::add(shot.species[i],shot.color[i],"");
    pond::init(backing,shot.seed,neon);
    pond::autoPlay=false;
    pond::style=shot.style;
    pond::setScene(shot.scene);
    pond::fade=1;
}
static void tap(int i){
    if(care::react(care::data.tank[i].id))pond::group[i].reaction=.9f;
}
static void direct(int shot,int frame){
    switch(shot){
    case 0:
        if(frame==13)tap(0);
        if(frame==34)pond::start(pond::FEED);
        if(frame==98)pond::setScene(1);
        break;
    case 1:
        if(frame==6)care::data.aerator=true;
        if(frame==12)pond::encounter();
        if(frame==75)pond::setScene(9);
        if(frame==108)tap(4);
        break;
    case 2:
        if(frame==12)pond::encounter();
        if(frame==51)tap(2);
        if(frame==82)pond::setScene(2);
        if(frame==122)tap(1);
        break;
    case 3:
        if(frame==11)pond::start(pond::FISHING);
        break;
    case 4:
        if(frame==2)pond::encounter();
        if(frame==12)care::data.aerator=true;
        if(frame==80)tap(4);
        if(frame==102)tap(0);
        break;
    case 5:
        if(frame==11)pond::start(pond::FISHING);
        if(frame==100)pond::visit();
        if(frame==183)tap(0);
        break;
    case 6:
        if(frame==0)ascii::whale=1;
        if(frame==55)pond::nap();
        if(frame==115)pond::scare();
        if(frame==166){pond::feedX=87;pond::start(pond::FEED);}
        break;
    }
}

static bool valid(){
    if(!care::valid(care::data) || (pond::action && pond::actionTime>15.f))return false;
    for(int i=0;i<care::data.count;i++){
        auto &p=pond::group[i];
        if(p.id!=care::data.tank[i].id || p.kind!=care::data.tank[i].species ||
           !(p.x>=0 && p.x<=240 && p.y>=0 && p.y<240 &&
             p.phase>=0 && p.phase<=50.f*pond::pi))return false;
    }
    return true;
}

static int film(FILE *out){
    int total=0;
    for(unsigned i=0;i<sizeof(takes)/sizeof(takes[0]);i++){
        const auto &shot=takes[i];
        openTake(shot);
        for(int f=0;f<fps*shot.seconds;f++){
            direct(i,f);
            pond::frame(front,dt);
            if(!valid() || fwrite(front,sizeof(front),1,out)!=1)return 3;
            ++total;
        }
        printf("take %u: t=%5.1f meals=%u pair=%d caught=%u escaped=%u active=%d\n",
            i,total*dt,pond::meals,pond::recentPair,pond::caught,pond::escaped,int(pond::action));
    }
    printf("%d frames @ %d fps\n",total,fps);
    return 0;
}

static int test(){
    unsigned total=0, landed=0, lost=0, bites=0, visits=0, meetings[6]={};
    for(int run=0;run<care::speciesCount;run++){
        care::init();
        care::data.count=0;
        for(int i=0;i<care::tankLimit;i++)care::add((run+i)%care::speciesCount,(run+i)%10,"");
        pond::init(backing,0x536ab311+run*241,neon);
        pond::autoPlay=true;
        bool active=false;
        for(int i=0;i<3000;i++){
            if(i%120==0)pond::setScene((run+i/120)%pond::sceneCount);
            if(i%200==0)pond::style=(run+i/200)%pond::styleCount;
            if(i%367==0)tap((i/367)%care::tankLimit);
            if(i%533==0)care::data.aerator=!care::data.aerator;
            pond::mirror=(i%1100)<80;
            pond::brightness=i%809<60?62:100;
            pond::frame(front,dt);
            ++total;
            if(!valid()){
                fprintf(stderr,"invalid state: run %d, frame %d, action %d, age %.2f\n",
                        run,i,int(pond::action),pond::actionTime);
                return 4;
            }
            if(!active && pond::pair.type)meetings[pond::pair.type]++;
            active=pond::pair.type!=0;
        }
        if(!pond::visits || !pond::meals || !pond::feeds ||
           (pond::canCast() ? !pond::casts : pond::casts!=0))return 5;
        landed+=pond::caught; lost+=pond::escaped; bites+=pond::meals; visits+=pond::visits;
    }
    printf("test frames=%u caught=%u escaped=%u bites=%u visits=%u encounters=%u/%u/%u/%u/%u\n",
           total,landed,lost,bites,visits,meetings[1],meetings[2],meetings[3],meetings[4],meetings[5]);
    if(!landed || !lost)return 6;
    for(int k=1;k<=5;k++)if(!meetings[k])return 7;
    return 0;
}
}

int main(int argc,char **argv){
    if(argc!=3){
        fprintf(stderr,"usage: preview {movie.raw|--test} art/themes.bin\n");
        return 1;
    }
    FILE *in=fopen(argv[2],"rb");
    if(!in)return 2;
    bool ok=fread(demo::atlas,1,themes::byteCount,in)==themes::byteCount && fgetc(in)==EOF;
    fclose(in);
    if(!ok)return 2;
    themes::assets=demo::atlas;
    if(!strcmp(argv[1],"--test"))return demo::test();
    FILE *out=fopen(argv[1],"wb");
    if(!out)return 3;
    int result=demo::film(out);
    return fclose(out)?3:result;
}
