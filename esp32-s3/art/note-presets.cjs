// 修改预设后运行 node art/note-presets.cjs。只需要 playwright-core 和装有中文字体的 Chrome。
const {chromium}=require('playwright-core');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const root=path.join(__dirname,'..');
const groups=[
 // 爱人表白
 ['鱼游了一圈，我又想了你一遍。',
  '我给你留了最后一口甜的。',
  '想牵着你的手，绕远一点回家。',
  '今天也想听你讲那些小事。',
  '我最喜欢的声音，是你开门回家。',
  '下次看海，还坐在你身边。',
  '如果你刚好看到这里，抱抱我吧。',
  '我爱你，今天也算数。'],
 // 为自己加油
 ['先做五分钟，看看会发生什么。',
  '今天的你，已经比昨天多试了一次。',
  '慢慢游，也能游出很远。',
  '把最难的事，拆成最小的一步。',
  '有些进步，只有你自己知道。',
  '写下今天做成的一件小事吧。',
  '允许自己停一下，再出发。',
  '还记得吗？上次你也做到了。'],
 // 英语单词
 ['ripple  涟漪','fin  鱼鳍','drift  漂流','coral  珊瑚',
  'tide  潮汐','shoal  鱼群','glimmer  微光','breathe  呼吸'],
 // 生活关怀
 ['喝一口水，顺便看看小鱼。',
  '把肩膀放松，让它们沉下来。',
  '抬头看看窗外最远的地方。',
  '今天的天空是什么颜色？',
  '给惦记的人发一句问候吧。',
  '站起来，跟着小鱼伸个懒腰。',
  '忙完这一件，记得好好吃饭。',
  '听一听，身边有什么声音？'],
 // 晚安好梦
 ['今天辛苦了，剩下的明天再想。',
  '小鱼替你值夜班，放心睡吧。',
  '把今天最开心的一刻带进梦里。',
  '晚安。愿你梦见会发光的海。',
  '松开眉头，慢慢呼一口气。',
  '给手机充电，也给自己充电。',
  '窗外的月亮，今晚归你。',
  '今天就到这里。明天见。']
];
(async()=>{
 const html=fs.readFileSync(path.join(root,'web/index.html'),'utf8');
 const raster=html.split('// NOTE_INK_START')[1].split('// NOTE_INK_END')[0];
 const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH||undefined});
 try{
  const page=await browser.newPage();
  await page.addScriptTag({content:raster});
  const chars=Array.from(new Set(groups.flatMap(g=>g.flatMap(v=>Array.from(v)))));
  const glyphs=await page.evaluate(seq=>seq.map(ch=>Array.from(noteRaster(ch+"a").slice(0,51))),chars);
  const dict=new Map(chars.map((ch,i)=>[ch,i]));
  assert(new Set(glyphs.map(a=>a.join(','))).size>chars.length*.88,'请先安装中文字体');
  let h='// 由 art/note-presets.cjs 生成，点阵与自定义留言使用相同的绘字方法。\n#pragma once\n#include "noteart.h"\nnamespace notepresets {\n';
  h+='alignas(4) static const noteart::Glyph alphabet[] FISH_ROM={\n';
  for(const [w,...bits] of glyphs)h+='{'+w+',{'+bits.join(',')+'}},\n';
  h+='};\nstruct Phrase {const char *text;uint8_t count;uint16_t glyphs[32];};\nstatic const Phrase groups[5][8] FISH_ROM={\n';
  assert.equal(groups.length,5);
  for(const group of groups){
   assert.equal(group.length,8);
   h+='{\n';
   for(const text of group){
    const ids=Array.from(text,ch=>dict.get(ch));assert(ids.length<=32);
    h+='{'+JSON.stringify(text)+','+ids.length+',{'+ids.join(',')+'}},\n';
   }
   h+='},\n';
  }
  fs.writeFileSync(path.join(root,'src/notepresets.h'),h+'};\n} // namespace notepresets\n','utf8');
  console.log('生成 40 条留言，共 '+chars.length+' 个字形。');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
