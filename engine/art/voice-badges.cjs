// 将实屏状态的短中文标签预排成 22 像素点阵。无需在板端加载整套字体。
const {chromium}=require('playwright-core');
const fs=require('node:fs'),path=require('node:path');
const labels=['请说话','请稍候','正在回答','正在聆听','连接服务','请再说一次','已切换','麦克风自检','暂不可用','未匹配玩法','已执行'];
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME_PATH});
 try {
  const page=await browser.newPage({offline:true});
  const rows=await page.evaluate(labels=>{
   const canvas=document.createElement('canvas');
   canvas.width=24;canvas.height=24;
   const g=canvas.getContext('2d',{willReadFrequently:true});
   g.font='bold 22px "Microsoft YaHei",sans-serif';
   g.textAlign='center';g.textBaseline='middle';
   return Array.from(new Set(labels.join(''))).map(c=>{
    g.clearRect(0,0,24,24);
    g.fillText(c,12,13);
    const p=g.getImageData(0,0,24,24).data;
    return [c,Array.from({length:24},(_,y)=>{
     let line=0;
     for(let x=0;x<24;x++)if(p[(y*24+x)*4+3]>94)line|=1<<x;
     return line;
    })];
   });
  },labels);
  if(new Set(rows.map(x=>x[1].join())).size!==rows.length)throw Error('请安装中文字体');
  let src='// 由 engine/art/voice-badges.cjs 生成\n#pragma once\nnamespace voicebadge {\nstatic constexpr uint32_t glyph[][24]={\n';
  for(const [c,r] of rows)src+='    {'+r.join(',')+'}, // '+c+'\n';
  src+='};\nstatic constexpr uint8_t words[][6]={\n';
  for(const s of labels)src+='    {'+[s.length,...Array.from(s,c=>rows.findIndex(([a])=>c===a))].join(',')+'}, // '+s+'\n';
  fs.writeFileSync(path.join(__dirname,'../src/voicebadge.h'),src+'};\n}\n');
 } finally {await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
