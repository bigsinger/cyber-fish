// 使用固定上游版本重建模型和字表，详见本目录 README。
const fs=require('node:fs'),path=require('node:path');
if(process.argv.length!==4)throw Error("需要 lvdou-tts 和 pinyin-data 的路径");
const lv=path.resolve(process.argv[2])+'/',py=path.resolve(process.argv[3])+'/';
const tts=(f,b)=>fs.writeFileSync(path.join(__dirname,f),b),r=f=>fs.readFileSync(f,'utf8').replace(/\r\n/g,'\n');
for (let [from,to] of [[lv+'MODEL_LICENSE.md','MODEL_LICENSE.md'],[lv+'LICENSE','LICENSE.lvdou'],[py+'LICENSE','LICENSE.pinyin']])tts(to,r(from))
const orig=r(lv+'src/lvdou.cpp')
const sym=orig.split('SYMS[VOCAB] = {')[1].split('};')[0].match(/"[^"]+"/g).map(q=>JSON.parse(q))
const map=n=>Object.fromEntries([...orig.split(n+'[][2] = {')[1].split('};')[0].matchAll(/\{"(.*?)", "(.*?)"\}/g)].map(m=>m.slice(1)))
const zero=map('ZERO'),norm=map('NORM'),tones=['\u0304','\u0301','\u030c','\u0300']
function parse(s){
 const accents=s.normalize('NFD'),a=tones.findIndex(x=>accents.includes(x)),syll=accents.replaceAll('u\u0308','v').replace(/[\u0300-\u036f]/g,'')
 let fin=zero[syll],i=0
 if(!fin){
  for(let j=8;j<29;j++)if(syll.startsWith(sym[j])&&(!i||sym[j].length>sym[i].length)&&syll.length>sym[j].length)i=j
  fin=syll.slice(i?sym[i].length:0)
  if(i>=19&&i<=21&&fin.startsWith('u'))fin='v'+fin.slice(1)
  if(fin==='i'&&i>=22)fin=i<=25?'iy':'ix'
  fin=norm[fin]||fin
 }
 const j=sym.indexOf(fin,29)
 if(j<0)return 0
 return i|(j<<5)|((a<0?5:a+1)<<12)
}
const dict=Buffer.alloc(2*(0xa000-0x4e00));let n=0
for(let l of r(py+'pinyin.txt').split('\n')){
 const m=l.match(/^U\+([0-9A-F]+): ([^, ]+)/)
 if(!m)continue
 const k=parseInt(m[1],16)
 if(k<0x4e00||k>=0xa000)continue
 const code=parse(m[2])
 if(code){dict.writeUInt16LE(code,(k-0x4e00)*2);n++}
}
console.log('covered',n)
tts('zh.bin',dict)
tts('lvdou.lvd',fs.readFileSync(lv+'models/lvdou-89kb.lvd'))
tts('data.S',[
'.section .rodata.ldata,"a",@progbits','.balign 4','.global lv_weights','lv_weights:','.incbin "lvdou.lvd"','.balign 4','.global lv_zh','lv_zh:','.incbin "zh.bin"',
'.asciz "CyberBox: di404/lvdou-tts 2f427a5, BZNSYP non-commercial; mozillazg/pinyin-data 5294a27"','.incbin "LICENSE.lvdou"','.incbin "MODEL_LICENSE.md"','.incbin "LICENSE.pinyin"',''].join('\n'))
