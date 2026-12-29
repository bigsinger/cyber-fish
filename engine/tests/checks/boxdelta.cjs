// 在本机回放 S3 屏幕请求，直接配对固件的增量编码器和网页的解码器。
// 在 VS x64 开发者命令行或已提供 CXX 的环境运行 node tests/checks/boxdelta.cjs。
// 不使用串口、网络或浏览器。Windows 默认使用 E:\temp，可用 BOX_TEST_TMP 指定其他临时目录。
'use strict';
const fs=require('node:fs'),os=require('node:os'),path=require('node:path');
const {spawnSync}=require('node:child_process');
const assert=require('node:assert/strict');
const root=path.resolve(__dirname,'../..');
const read=name=>fs.readFileSync(path.join(root,name),'utf8');
const remote=read('src/remote.h');
const N=240*240,FULL=N*2+8;
const win=process.platform==='win32';
function source(signature){
 const start=remote.indexOf(signature),end=remote.indexOf('\n}',start);
 assert.ok(start>=0&&end>start,'找不到 '+signature);
 return remote.slice(start,end+2);
}

// 仅替换 ESP-IDF 外设、信号量与网络输出。capture、screen 和 boxdelta::send 均使用仓库源码。
const harness=String.raw`#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#define CYBERBOX_S3 1
constexpr int W=240,H=240;
using esp_err_t=int;
constexpr int ESP_OK=0,ESP_FAIL=-1;
using TickType_t=int;
#define pdMS_TO_TICKS(t) (t)
struct httpd_req_t{char uri[80];};
static int fault;
static int attempts,allocs,allocated;
static uint32_t esp_random(){return 0xfffffffdU;}
static void* ps_malloc(size_t n){
 ++attempts;
 if(fault==1||fault==3||(fault==2&&attempts==2))return nullptr;
 ++allocs;allocated+=n;return calloc(1,n);
}
static int status(unsigned code){fwrite(&code,4,1,stdout);return 0;}
static int fail(httpd_req_t*,const char* s,const char*){return status(atoi(s));}
static bool permitted(httpd_req_t*){return fault!=6;}
static void httpd_resp_set_type(httpd_req_t*,const char*){}
static void httpd_resp_set_hdr(httpd_req_t*,const char*,const char*){}
static int httpd_resp_send_500(httpd_req_t*){return status(500);}
static int httpd_resp_send(httpd_req_t*,const char *p,unsigned n){
 if(fault==7){status(502);return -1;}
 status(200);status(n);fwrite(p,1,n,stdout);return 0;
}
// 模拟 TCP 分段写，确保实际发出的头和内容长度、重试游标一致。
static int httpd_send(httpd_req_t*,const char *p,int length){
 static int remain;
 if(fault==7){status(502);return -1;}
 int written=0;
 if(!remain){
  const char expected[]="HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: ";
  char buf[128]={};memcpy(buf,p,length>127?127:length);
  if(strncmp(buf,expected,strlen(expected)))abort();
  char *end;remain=strtol(buf+strlen(expected),&end,10);
  const char suffix[]="\r\nCache-Control: no-store\r\n\r\n";
  if(strncmp(end,suffix,strlen(suffix)))abort();
  written=(int)(end-buf+strlen(suffix));
  status(200);status(remain);
 }
 if(length-written!=remain)abort();
 int n=remain>480?480:remain;
 fwrite(p+written,1,n,stdout);remain-=n;
 return n+written;
}
#include "boxdelta.h"
#include "paneltone.h"
namespace boxgame {
 struct { int mode,fest; } data={1,0};
 struct Props{int num,extra; struct {int k;} props[3];};
 static Props decor(){return {};}
 static bool burstActive;
}
namespace live {static void publish(){}}
namespace remote {
// 实屏处于唤醒状态，镜像真实 HTTP 工作区中用于判定预采集的字段。
static struct Workspace { struct { struct { bool paused; } state; } http; } active, *work=&active;
static bool online=true,ready=false,needFrame=false;
static uint32_t updates,clockMs;
static uint32_t millis(){return clockMs;}
static uint16_t *photo,frame[W*H];
static bool xSemaphoreTake(bool &s,int){bool previous=s;s=false;return previous;}
static void xSemaphoreGive(bool &s){s=true;}
${source('static void capture(')}
static void signal(bool &flag) {
 xSemaphoreGive(flag);
 if(fault==4)return; // 超时前未领取请求
 if(fault==5){needFrame=false;return;} // 超时前已领取，稍后完成复制
 capture(frame,fault==8?35:100);
}
${source('static esp_err_t screen(').replace('xSemaphoreGive(needFrame);','signal(needFrame);')}
}
int main(){
#ifdef _WIN32
 _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
 httpd_req_t req;
 while(fread(&req,1,sizeof(req),stdin)==sizeof(req)){
  if(fread(&fault,4,1,stdin)!=1||fread(remote::frame,2,W*H,stdin)!=W*H)return 1;
  if(remote::needFrame){
    remote::capture(remote::frame,100);
    remote::clockMs+=(attempts%2)?16:84;
  }
  attempts=0;remote::screen(&req);
  if(fault==5)remote::ready=true;
 }
 status(allocs);status(allocated);
 return ferror(stdout)?2:0;
}
`;
function execute(cwd,cmd,args,options={}){
 const r=spawnSync(cmd,args,{cwd,windowsHide:true,env:{...process.env,TMP:cwd,TEMP:cwd},...options});
 if(r.error)throw r.error;
 if(r.status!==0)throw Error(cmd+' '+r.status+'\n'+r.stderr+'\n'+r.stdout.slice(0,1200));
 return r.stdout;
}
function encode(cwd,requests){
 for(const f of ['boxdelta.h','paneltone.h'])fs.copyFileSync(path.join(root,'src',f),path.join(cwd,f));
 fs.writeFileSync(path.join(cwd,'main.cpp'),harness);
 const exe=path.join(cwd,win?'test.exe':'test');
 const compiler=process.env.CXX||(win?'cl':'c++');
 execute(cwd,compiler,/^cl(\.exe)?$/i.test(path.basename(compiler))
  ? ['/nologo','/std:c++17','/utf-8','/O2','main.cpp','/Fe:test.exe']
  : ['-std=c++17','-O2','main.cpp','-o',exe]);
 const input=Buffer.concat(requests.flatMap(q=>{
  const h=Buffer.alloc(84);h.write(q.uri);h.writeUInt32LE(q.fault,80);
  return [h,Buffer.from(q.frame.buffer)];
 }));
 return execute(cwd,exe,[],{input,maxBuffer:input.length});
}

function plan(){
 let seq=0xfffffffd,seed=42;
 const random=()=>seed=(Math.imul(seed,1664525)+1013904223)>>>0;
 const pixels=new Uint16Array(N),requests=[],a={expected:seq,baseId:seq,rgb:new Uint16Array(N).fill(3843)},b={};
 function next(client=a,size=0,drop=false,fault=0,uri=null){
  const ref=client.expected||0;
  const q={client,uri:uri||'/screen?delta='+ref,frame:pixels.slice(),size,drop,fault};
  requests.push(q);
  if([0,2,3,7,8].includes(fault)&&!uri){
   seq=((seq+1)>>>0)||1;q.id=seq;
   if(!drop&&fault!==7)client.expected=seq;
  }
 }
 for(const f of [1,4,5,6])next(a,0,false,f);
 next(a,FULL); // 首次访问，即使误撞设备初始随机数也不可读未初始化的基准帧
 next(a,FULL,false,2); // 差分缓冲分配失败时仍可直接发送完整帧
 next(a,8); // 静止，序号回绕，跳过 0
 pixels[N-1]=0xfffe;next(a,14);
 pixels[13]=9;next(a,0,false,7);next(a,14); // 发送失败，上一基准可重试
 pixels[0]=7;next(a,14);
 pixels[1]=2;pixels[4]=3;next(a,20); // 间隔 2 个相同像素，合并为 4 像素
 pixels[1]=7;pixels[5]=8;next(a,20); // 间隔 3，拆为两段
 for(const n of [32767,32768,57595,57596,N]){
  for(let j=0;j<n;j++)pixels[j]^=0xffff;
  next(a,Math.min(FULL,8+2*n+4*Math.ceil(n/32767)));
 }
 next(a,8,true);next(a,FULL); // 客户端漏收
 next(b,FULL,false,3); // 无法分配新的采集帧时，淘汰较旧的基准
 next(a,8);next(b,8);next(b,8);
 for(let j=0;j<60;j++){
  pixels[(j*317)%N]^=0x3fef;
  next(a,14);next(b,14); // 两台手机各自引用上一帧，异步交替仍为单像素增量
 }
 for(let j=0;j<4;j++){
  pixels[1200+j]^=17;
  next(b,14)
 }
 next(a,20); // 慢客户端不被快客户端挤掉
 for(const f of [4,5])next(a,0,false,f);
 next(b,8);next(a,8);
 for(const uri of ['/screen','/medium','/fast'])next(a,0,false,8,uri);
 for(const [uri,size] of [['/screen',N*2],['/medium',N/2],['/fast',N*2/9]])next(b,size,false,0,uri);
 next(b,8);
 const c={};
 next(c,FULL);next(b,8);next(a,FULL); // 第三客户端替换最旧基准
 pixels[0]=0x1191;next(b,14);next(a,14);
 for(let n=0;n<80;n++){
  const changes=[1,11,128,400,3500,30000,70000,0][n%8];
  for(let j=0;j<changes;j++)pixels[(random()>>>8)%N]^=random()>>>16;
  next(n%7<2?b:a,0,n%13===0);
 }
 // 组合紧凑帧、缓存未命中、哈希冲突、隔行变化、交替请求与强制全帧。
 for(let n=0;n<120;n++){
  if(n%12===0)pixels.fill(0);
  if(n%12===1)pixels[N-1]=0x8888;
  if(n%12===2)for(let i=0;i<N;i+=2)pixels[i]=random()>>>16;
  if(n%12===3)for(let i=0;i<N;i++)pixels[i]=random()>>>16;
  if(n%12>3)for(let i=0;i<1250;i++)pixels[random()%N]=random()>>>19;
  next(n%3?a:b,0,n%17===0);requests.at(-1).uri+='&p=1'
 }
 // 新编码混合短跳、两个长跳边界、同色段跨越不变像素、连续整屏和强制全帧。
 for(let turn=0;turn<7;turn++){
  pixels.fill(turn*3123);
  next(a);requests.at(-1).uri+='&p=2';
  for(const skip of [0,1,14,15,255,256,3839,3840,57599]){
   for(let i=skip;i<Math.min(N,skip+3+turn*64);i++)pixels[i]^=0x5bc3;
   next(a);requests.at(-1).uri+='&p=2'
  }
  for(let j=0;j<N;j++)pixels[j]=random()>>>16;
  next(b);requests.at(-1).uri+='&p=2';
  for(let i=0;i<200;i++){
   let p=random()%N;
   pixels.fill(random()>>>16,p,p+random()%26)
  }
  next(b);requests.at(-1).uri+='&p=2'
 }
 return requests;
}

async function replay(requests,output){
 let cursor=0,full=0,diffs=0,still=0;
 const decoder=read('web/boxframe.js');
 const load=binary=>new Function('binary',decoder+'\nreturn boxFrame;')(binary);
 const code=()=>{const n=output.readUInt32LE(cursor);cursor+=4;return n};
 for(const [i,q] of requests.entries()){
  const status=code();
  if([1,4,5,6,7].includes(q.fault)){
   assert.equal(status,{1:503,4:503,5:503,6:401,7:502}[q.fault]);continue
  }
  assert.equal(status,200);
  const n=code(),packet=output.subarray(cursor,cursor+n);
  cursor+=n;
  if(q.size)assert.equal(n,q.size,'请求 '+i+' 长度');
  if(!q.id){
   const step=q.uri==='/fast'?3:q.uri==='/medium'?2:1;
   assert.equal(n,N*2/(step*step));
   const gain=q.fault===8?89:256,scale=v=>(v*gain+128)>>8;
   let j=0;
   for(let y=step>>1;y<240;y+=step)for(let x=step>>1;x<240;x+=step){
    const color=q.frame[y*240+x];
    assert.equal(packet.readUInt16LE(j),scale(color>>11)<<11|scale(color>>5&63)<<5|scale(color&31));
    j+=2
   }
   continue
  }
  assert.ok(n>=8&&n<=FULL&&!(n%2));
  assert.equal(packet.readUInt32LE(0),q.id);
  if(n===FULL){++full;assert.equal(packet.readUInt32LE(4),0)}
  else if(n===8)++still;
  else ++diffs;
  const frame=load(async (client,url)=>{
   assert.equal(client,q.client);assert.equal(url,q.uri.replace(/&p=[12]$/,'')+'&p=2');
   if(q.drop)throw Error('丢帧');
   return packet;
  });
  if(q.drop){await assert.rejects(frame(q.client),/丢帧/);continue}
  const rgb=await frame(q.client);
  assert.equal(q.client.baseId,q.id);
  assert.equal(rgb.length,N);
  assert.equal(rgb.findIndex((x,j)=>x!==q.frame[j]),-1,'像素不符，请求 '+i);
 }
 const allocs=code(),bytes=code();
 assert.equal(allocs,4);assert.equal(bytes,4*(FULL+128));
 assert.equal(cursor,output.length);
 console.log('PSRAM 分配 '+allocs+' 次，共 '+bytes+' 字节。');
 // 短包、奇数长度、残缺首帧、错误基准、差分越界、长度零、尾部截断、跳过缺少长度。
 for(const bad of [new Uint8Array(7),new Uint8Array(9),...[ [1,0,0,0], [2,0,9,0], [2,0,1,0,57599,2,3,4], [2,0,1,0,65534,65535], [2,0,1,0,65535,0], [2,0,1,0,65534,65280],
  [2,0,1,0,65532,15],[2,0,1,0,65533,0x1f0],[2,0,1,0,65532,0xf0],[2,0,1,0,65532,0xff,57599,0],
  [2,0,1,0,0,0], [2,0,1,0,0,2,7], [2,0,1,0,0] ].map(a=>new Uint16Array(a))]){
  const s={baseId:1,rgb:new Uint16Array(N)};
  await assert.rejects(load(async()=>bad)(s));
  assert.equal(s.baseId,0,'坏包后必须重取完整帧');
 }
 console.log(requests.length+' 个请求通过，完整帧 '+full+'，增量帧 '+diffs+'，静止帧 '+still+'。异常包均已拒绝。');
}

async function main(){
 const tmp=process.env.BOX_TEST_TMP||(win?'E:\\temp':os.tmpdir());
 const parent=fs.realpathSync(tmp),cwd=fs.mkdtempSync(path.join(parent,'boxdelta-'));
 try{
  const requests=plan();
  await replay(requests,encode(cwd,requests));
 }finally{
  assert.equal(path.dirname(fs.realpathSync(cwd)),parent);
  fs.rmSync(cwd,{recursive:true,force:true});
 }
}
main().catch(e=>{console.error(e);process.exitCode=1});
