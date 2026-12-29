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
  '今天就到这里。明天见。'],
 // 鱼缸日记
 ['小丑鱼的白腰带，你数清了吗？',
  '今天的小鱼，谁先来吃早饭？',
  '冒一个泡泡，带走一个小烦恼。',
  '小虾在水草里，偷偷换了件新衣。',
  '猜猜看，下一条咬钩的会是谁？',
  '跟着鱼尾摆一摆，松松肩膀。',
  '鲸鱼路过时，替我向大海问好。',
  '鱼群拐了个弯，又游回你身边。'],
 // 烟花心愿
 ['倒数三声，我们一起许个愿。',
  '这一朵爱心烟花，专门放给你。',
  '给今天的小胜利，放一场烟花吧！',
  '你挑颜色，我来点亮夜空。',
  '想把最亮的那一秒，留给我们。',
  '听，下一朵烟花正在赶来的路上。',
  '等最后一颗火星落下，再抱一会儿。',
  '愿下次看烟花，身边还是你。'],
 // 农场四季
 ['种一颗番茄，给明天留个盼头。',
  '小苗刚刚探头，别急着催它长大。',
  '今天的第一颗草莓，留给谁呢？',
  '听见小鸡叫了吗？田里该浇水啦。',
  '等向日葵开了，一起去晒太阳吧。',
  '下雨了，菜地也在大口喝水。',
  '收一筐玉米，分一半给邻居。',
  '南瓜熟了，今晚来碗热汤吧。'],
 // 萌宠来信，保留原来猫屋与汪队的全部内容
 ['喵，沙发上给你留了个暖窝。',
  '放下鼠标，借我一只手挠下巴。',
  '你慢慢忙，我负责把阳光睡暖。',
  '毛线球滚远了，你陪我找找吗？',
  '跟我一起，伸一个长长的懒腰。',
  '我慢慢眨眼的时候，也在说喜欢你。',
  '今天的呼噜声，送给辛苦的你。',
  '关灯吧，我在被角陪你。',
  '听见钥匙响，我的尾巴先到门口。',
  '球捡回来啦，再扔一次好不好？',
  '穿上鞋，我们去闻闻雨后的草地。',
  '把手给我，今天也要击个掌。',
  '你走慢一点，我想多陪你一会儿。',
  '飞盘交给我，烦恼先放在长椅上。',
  '合影倒数三秒，谁的耳朵竖得最高？',
  '不开心的话，我把下巴搁在你膝上。'],
 // 草原牧歌
 ['草尖挂着晨露，马蹄刚好绕过它。',
  '白云在山腰，白羊在山脚。',
  '牧场的风，吹得耳朵痒痒的。',
  '远处传来铃声，是牛群回家了。',
  '顺着鹰的影子，去看看山那边。',
  '风吹过去，草地也有了海浪。',
  '小马低下头，碰了碰水里的云。',
  '夕阳把归途，铺成一条金色小路。'],
 // 星海夜读
 ['连成一线的三颗星，是猎户的腰带。',
  '北斗七星藏在大熊座里。',
  '小熊座的尾巴尖上，有一颗北极星。',
  '找找仙后座，像不像字母 W？',
  '织女星住在天琴座，你找到它了吗？',
  '牛郎星两侧，各有一颗较暗的星。',
  '人马座像一把茶壶，壶嘴朝哪儿呢？',
  '流星划过时，记得许个小小的愿。'],
 // 夜市烟火
 ['热锅刚响，巷口就多了一排人。',
  '来，第一串糖葫芦分给你。',
  '今天的烦恼，少放一点辣。',
  '一手提着小吃，一手牵着你。',
  '趁面还热，坐下来慢慢吃吧。',
  '灯笼下那张空凳子，留给晚归的你。',
  '小摊收了，烤红薯的香气还在。',
  '夜深了，留一盏灯等摊主回家。'],
 // 城市旅程
 ['起飞啦！窗边的云离你近了一点。',
  '列车靠站，记得带好一路的好心情。',
  '等红灯时，看看路旁开了什么花。',
  '码头响了一声汽笛，有船回来了。',
  '车停好了，剩下这段路一起散步吧。',
  '在出站口踮脚找你的人，是我。',
  '晚班机落地了，接你的人也到了。',
  '车窗掠过万家灯火，总有一盏为你亮。'],
 // 信仰之光
 ['清晨的第一声钟响，送给远方的你。',
  '愿心里有光，脚下有路。',
  '静静坐一会儿，听一听风声。',
  '愿今天相遇的人，都被温柔相待。',
  '一盏灯可以点亮另一盏灯。',
  '今天，向帮助过你的人说声谢谢。',
  '愿所念之人，平安归来。',
  '在心里给自己留一小片安静。'],
 // 独立的通用分类，不参与自动跟随。
 require('./mao.json')
];
const themes=['鱼缸日记','烟花心愿','农场四季','萌宠来信','草原牧歌','星海夜读','夜市烟火','城市旅程','信仰之光','毛主席语录'];
const core=5; // 低配版只打包原有五组。原字形顺序和预设编号不变。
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
  const baseChars=new Set(groups.slice(0,core).flatMap(g=>g.flatMap(v=>Array.from(v))));
  for(const [i,[w,...bits]] of glyphs.entries()){
   if(i===baseChars.size)h+='#if defined(CYBERBOX_S3)\n';
   h+='{'+w+',{'+bits.join(',')+'}},\n';
  }
  h+='#endif\n';
  h+='};\nstruct Phrase {const char *text;uint8_t count;uint16_t glyphs[32];};\n';
  assert.equal(groups.length,core+themes.length);
  assert.equal(new Set(groups.flat()).size,groups.flat().length);
  for(const [f,group] of groups.entries()){
   if(f===core)h+='#if defined(CYBERBOX_S3)\n';
   assert.equal(group.length,f===8?16:f===14?24:8);
   h+='static const Phrase group'+f+'[] FISH_ROM={\n';
   for(const text of group){
    const ids=Array.from(text,ch=>dict.get(ch));assert(ids.length<=32);
    h+='{'+JSON.stringify(text)+','+ids.length+',{'+ids.join(',')+'}},\n';
   }
   h+='};\n';
  }
  h+='#endif\nstatic const Phrase *const groups[] FISH_ROM={\n';
  for(const i of groups.keys())h+=(i===core?'#if defined(CYBERBOX_S3)\n':'')+'group'+i+',\n';
  h+='#endif\n};\nconstexpr uint8_t offsets[]={0,0,\n';
  let count=0;
  for(const [i,g] of groups.entries())h+=(i===core?'#if defined(CYBERBOX_S3)\n':'')+(count+=g.length)+',\n';
  h+='#endif\n};\n#if defined(CYBERBOX_S3)\n';
  h+='constexpr const char *themes[]={'+themes.map(t=>JSON.stringify(t)).join(',')+'};\n';
  h+='#endif\n} // namespace notepresets\n';
  fs.writeFileSync(path.join(root,'src/notepresets.h'),h,'utf8');
  const art=path.join(root,'../docs/prototype/art.js');
  if(fs.existsSync(art)){
   const source=fs.readFileSync(art,'utf8'),i=source.indexOf('window.presets=['),j=source.indexOf('window.plainColors=');
   assert(i>=0&&j>i);
   const raw='[\n'+groups.map(g=>' '+JSON.stringify(g)).join(',\n')+'\n]';
   fs.writeFileSync(art,source.slice(0,i)+'window.presets='+raw+';\nwindow.noteThemes='+JSON.stringify(themes)+';\n'+source.slice(j),'utf8');
  }
  console.log('生成 '+groups.flat().length+' 条留言，共 '+chars.length+' 个字形，基础版 '+baseChars.size+' 个。');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
