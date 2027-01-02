// 为桌面 C 编译器生成测试常量。板端直接嵌入二进制，无需此文件。
const fs=require('node:fs'),path=require('node:path');
if(!process.argv[2])throw Error('请提供临时输出目录');
const read=f=>fs.readFileSync(path.join(__dirname,f));
const weight=read('lvdou.lvd'),dict=read('zh.bin');
if(weight.length!==89163||dict.length!==0x5200*2)throw Error("模型或字表大小不正确");
const rows=a=>a.map((x,i)=>i%100?x:'\n'+x).join(',');
const data='const uint8_t lv_weights[89163]={'+rows(Array.from(weight))+'};\n'+
 'const uint16_t lv_zh[0x5200]={'+rows(Array.from({length:dict.length/2},(_,i)=>dict.readUInt16LE(2*i)))+'};\n';
fs.mkdirSync(process.argv[2],{recursive:true});
fs.writeFileSync(path.join(process.argv[2],'lvdata.h'),data);
