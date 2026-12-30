// 互动按钮统一使用 24 单位线性图标，颜色跟随控制台。
(()=>{
'use strict';
const svg=d=>'<svg viewBox="0 0 24 24" aria-hidden="true" stroke-linejoin="round"><path d="'+d+'"/></svg>';
const spark='M12 2L13.5 7.5L19 9L13.5 10.5L12 16L10.5 10.5L5 9L10.5 7.5Z';
const star='M12 2L14.9 8.6L22 9.4L16.6 14.2L18 21.3L12 17.7L6 21.3L7.4 14.2L2 9.4L9.1 8.6Z';
const paths={
 fireworks:[
  // 单发、三连发、齐射、爱心
  'M10 21L9 13L15 7L16 3L21 2L22 4L21 9L17 10L11 16M12 10L17 15L21 9M16 3L21 8M6 13L3 16M5 19L3 21',
  'M12 21V10M9 12.5L12 9L15 12.5M7 21Q6.5 17 2 13M17 21Q17.5 17 22 13M12 2V4M9 5L7.5 3.5M15 5L16.5 3.5M4 9H2M20 9H22',
  'M12 22V13M12 6V3M3 10H6M18 10H21M8 6L5 3M16 6L19 3M5 17L8 14M16 14L19 17M2 21L5 19M19 19L22 21M12 10h.01',
  'M12 21C9 18.4 2 13 2 8.5C2 3.3 8.2 1 12 6C15.8 1 22 3.3 22 8.5C22 13 15 18.4 12 21ZM6 9Q6 7 8 7',
  // 星雨、双环、瀑布、压轴
  spark+'M4 14L2 17M9 17L6 21M17 16L14 20M22 12L20 15',
  'M16 12A7 7 0 1 1 2 12A7 7 0 0 1 16 12M8 12A7 7 0 1 1 22 12A7 7 0 0 1 8 12',
  'M3 5Q7 2 12 5Q17 2 21 5M12 5V18M12 5Q6 5 6 13V16M12 5Q18 5 18 13V16M6 20V21M18 20V21',
  'M4 17L2 7L8 11L12 3L16 11L22 7L20 17ZM5 21H19M12 12V13'
 ],
 farm:[
  // 播种、浇水、施肥、收获
  'M2 20H22M12 20V14M12 14Q4 15 3 7Q11 6 12 14ZM12 11Q12 3 21 3Q21 12 12 11Z',
  'M12 2C9 7 4.5 11 4.5 15A7.5 7.5 0 0 0 19.5 15C19.5 11 15 7 12 2ZM8.5 15Q8.5 18 12 18.5',
  'M8 7L5 2L10 3L12 2L14 3L19 2L16 7M7 7H17M8 7Q1 15 4 20Q5 22 12 22Q19 22 20 20Q23 15 16 7M9 15H15M12 12V18',
  'M2 10H22L19 21H5ZM6 10L11 3M18 10L13 3M8 14L9 17M16 14L15 17M12 14V17',
  // 唤鸡、晴雨、蝴蝶、丰收节
  'M15 6C9 5 11 1 14 3C15 1 18 2 17 6M21.5 10H18Q18 4 13 6Q9 7 10 12Q6 12 3 9Q2 20 11 20Q18 20 18 14L21.5 10ZM15 9.5h.01M9 20V22M14 20V22',
  'M11 6A4 4 0 0 0 4 11M6 2V3M2 6H3M11 3L12 2M6 16A3 3 0 0 1 8 10.5A5.5 5.5 0 0 1 18.7 12A2 2 0 0 1 19 16ZM10 19L9 21M16 19L15 21',
  'M12 10C2-3-1 8 6 13C0 21 10 23 12 14C14 23 24 21 18 13C25 8 22-3 12 10ZM12 10V14M10 3L12 5L14 3M6 13L8 12M18 13L16 12',
  'M12 22V5M12 8Q8 5 12 2Q16 5 12 8ZM12 14Q5 14 5 8Q12 8 12 14ZM12 14Q19 14 19 8Q12 8 12 14ZM12 20Q5 20 5 15M12 20Q19 20 19 15M18 3H22M20 1V5'
 ],
 cats:[
  // 喂食、抚摸、逗猫、毛线球
  'M3 12H21Q20 20 15 20H9Q4 20 3 12ZM5 12Q4 8 8 8Q8 4 12 4Q16 4 16 8Q20 8 19 12M10 16H14',
  'M12 11C9 11 3 18 6 20C8 22 10 20 12 20C14 20 16 22 18 20C21 18 15 11 12 11ZM8 3a2 2.5 0 1 0 .01 0M16 3a2 2.5 0 1 0 .01 0M3.5 8.5a1.5 2 0 1 0 .01 0M20.5 8.5a1.5 2 0 1 0 .01 0',
  'M3 21L13 11M7 17C3 9 13 3 21 3C21 11 15 21 7 17ZM12 12L12 9M10 14L15 14',
  'M19 11A8.5 8.5 0 1 1 2 11A8.5 8.5 0 0 1 19 11ZM4 6Q7 13 16 17M7 4Q10 10 18 13M12 8L16 5M8 12L4 16M14 19Q16 23 22 19',
  // 打盹、伸懒腰、追光、合影
  'M18 17A9 9 0 0 1 8 3A9.5 9.5 0 1 0 21 16ZM17 3V10M13.5 6.5H20.5',
  'M2 19H5L7 14L11 18H16L17 13L19 15H21L22 13V18Q21 20 18 20H13M7 14Q8 6 12 9L16 14M10 9C3 8 4 2 8 3',
  'M13 3H21V11M21 3L11 13M3 8V12M1 10H5M17 16V22M14 19H20M4 18H8M6 16V20',
  'M5 7H8L10 4H14L16 7H19Q22 7 22 10V17Q22 20 19 20H5Q2 20 2 17V10Q2 7 5 7ZM16 13A4 4 0 1 1 8 13A4 4 0 0 1 16 13ZM19 10h.01'
 ],
 space:[
  'M6 5v14M19 5l-10 7 10 7z','M18 5v14M5 5l10 7-10 7z',
  'M3 6h3q3 0 6 6t6 6h3m-3-3 3 3-3 3M3 18h3q2 0 4-3M14 8q2-2 4-2h3m-3-3 3 3-3 3',
  'M13 3L4 12M21 3L11 13M21 11L13 19M3 17V21M1 19H5M11 18V22M9 20H13',
  'M19 2L5 10A6 6 0 1 0 14 19L22 5M20 10L15 15M15 7L9 11M11 16A3 3 0 1 1 5 16A3 3 0 1 1 11 16',
  'M4 12L14 2M9 14L19 4M13 19L22 10M3 16v4m-2-2h4m4 0v4m-2-2h4',
  'M5 5L10 10M8 13L5 18M12 11L18 8M3 2a2 2 0 1 0 .01 0M11 9a2.5 2.5 0 1 0 .01 0M20 5a2 2 0 1 0 .01 0M4 17a2 2 0 1 0 .01 0',
  'M12 2a10 10 0 1 0 .1 0M9 9a3 3 0 1 1 4 2.8Q12 12 12 14M12 17v.1'
 ]
};
paths.dogs=[paths.cats[0],paths.cats[1],
 'M2 14a10 4 0 1 0 20 0 10 4 0 1 0-20 0m2-6 6-3m3 2 6-3M5 14q7 3 14 0',
 'M12 3a9 9 0 1 0 .1 0M4 8q10-1 12 12M8 4q1 10 12 12',
 'M2 10l5-6 6 2 4-1 5 5-9 10-4-1-7-9zm6 2 5-6m-3 4 7 6m-9-2 5 5',
 'M4 11a8 8 0 1 1 3 7M4 5v6h6M9 12a3 3 0 1 0 6 0 3 3 0 1 0-6 0',
 paths.cats[4],paths.cats[7]];
// 组件和全局面板共用标题图标与折叠行为。
paths.pets=[paths.cats[0],paths.cats[1],paths.cats[2],paths.dogs[3],paths.cats[4],paths.dogs[5],paths.cats[6],paths.cats[7]];
const wing='M2 6q8 0 10 10 2-10 10-10',leaf='M3 21L14 10M6 17C0 4 17 7 20 3q2 18-14 14Z',sun='M12 2v4m0 12v4M2 12h4m12 0h4M8 12a4 4 0 1 0 8 0 4 4 0 1 0-8 0';
const tent='M3 9l3-5h12l3 5q-3 5-6 0-3 5-6 0-3 5-6 0M5 12v8h14v-8',people='M9 4a4 4 0 1 1-.1 0M2 21q0-14 14-4v4m0-17q6 2 1 7m0 3q5 1 5 7';
paths.grass=[leaf,people,'M1 17h12l8-10m-7 0h7v7M4 12h5M2 7h4',wing,wing+'M2 12l5 5 4-3',paths.farm[5],spark,people];
paths.market=[people,tent,'M3 12h18q-2 12-15 6zM9 3v5m6-5v5','M3 8h18v13H3zM7 8a5 5 0 0 1 10 0',sun,'M6 20q5-3 0-8t0-8m6 16q5-3 0-8t0-8m6 16q5-3 0-8t0-8',people,tent+'M5 15h14'];
const plane='M2 21h20M2 10l5 1 1-8 3 1 3 5 6-2q5 2-1 4L6 16Z',car='M3 18V9l3-5h12l3 5v9H3ZM3 10h18M6 14h2m8 0h2m-13 4v3m14-3v3',train='M6 18V4h12v14H6ZM6 11h12M4 22l4-4m8 0 4 4M9 14h1m4 0h1',ship='M2 12l10-4 10 4-4 7H6ZM6 10V5h12v5M12 5V2';
paths.city=[plane,'M2 21h20M2 6l5 3 6-6 2 1-2 7 8 3-1 3-17-5Z',car,car+'M9 2h6',train,train+'M1 6h3m-3 5h3',ship,ship+'M1 22h22'];
paths.faith=[spark,'M8 12h8v9H8ZM12 2q-6 8 0 8t0-8',wing,star,sun,'M6 18a4 4 0 1 1 0-8 6 6 0 0 1 12 0 4 4 0 1 1 0 8Z',star,spark+'M2 20h20'];
// 两端共用一个分类栏和一套点缀边界。节日里的烟花和快捷入口共用同一份选择。
window.sceneAccents=(()=>{
 const names='暖阳 雷雨 飞雪 金斑蝶 蓝闪蝶 紫粉蝶 白云 夕照云 紫霞云 小雀 白鸽 鸽群 小号壁炉火 中号壁炉火 大号壁炉火 炭火微燃·小 炭火微燃·中 炭火微燃·大 炭火旺燃·小 炭火旺燃·中 炭火旺燃·大'.split(' ');
 // 预留 30、31 给用户导入的图片。既有 ID 不随分类和新素材的顺序改变。
 names.push('','','雁阵','海鸥群','燕群','金蝶群','蓝蝶群','彩蝶群','采蜜蜂群','蜜蜂花环','层云海','夕照云霞','棉花云群','紫暮云带');
 const bounds=[[28,28],[36,36],[38,38],[18,18],[24,24],[31,31],[27,16],[36,20],[44,23],[19,18],[28,22],[39,26],[48,40],[72,60],[96,80],[48,40],[72,60],[96,80],[48,40],[72,60],[96,80]];
 bounds.push([32,32],[32,32],[65,42],[61,40],[57,40],[52,38],[52,38],[60,43],[54,39],[49,46],[104,30],[93,29],[82,37],[106,26]);
 const groups='节日 天气 蝴蝶 云彩 飞鸟 烟花 火焰'.split(' '),starts=[0,9,12,15,18,21,21,30];
 const custom=k=>k===30||k===31;
 const kind=k=>custom(k)?7:k>=40?3:k>=35?2:k>=32?4:starts.findIndex((start,j)=>k>=start&&k<starts[j+1]);
 const el=id=>document.getElementById(id);
 function icon(k){
  const i=document.createElement('i'),v=(k-9)%3;
  i.className='accentArt';i.setAttribute('aria-hidden','true');
  const cloud='<path d="M17 42a10 10 0 0 1 1-20 15 15 0 0 1 29 1 10 10 0 0 1 0 19Z"/><path d="M10 39q15-9 35-4l11-1q-3 10-21 10H17Z" opacity=".5" fill="#547eb8"/>';
  const bird='<path d="M5 26l12-1Q19 19 26 22Q45 5 56 10L39 29L59 40L45 41L50 48Q30 48 21 33Z"/><path d="M22 28Q31 27 47 17L32 36L45 43Z" fill="#6da2cd"/><circle cx="19" cy="26" r="2" fill="#1b2440"/>';
  const body=['#fca539','#53dcf6','#f07aca'][v];
  let color='#f9ebcf',art;
  if(k>=40){
   // 叠云以天空、光晕及不同轮廓区分，同一缩略图用于拖动定位。
   const [sun,far,mid,near]=[
    ['#fff8ce','#4784ae','#9bc7e9','#f1fbff'],['#fff495','#c3657c','#f49667','#ffe0a1'],
    ['#ffdc7d','#77b3db','#abd9f5','#ffffff'],['#ffd4f9','#6e5da3','#b998eb','#efcaff']
   ][k-40];
   const puff=(x,y,s,fill)=>'<g transform="translate('+x+' '+y+') scale('+s+')" fill="'+fill+'">'+cloud+'</g>';
   color=near;
   art='<circle cx="'+(k===41?33:46)+'" cy="22" r="12" fill="'+sun+'"/>'+
    '<path d="M5 31Q9 19 21 24Q29 11 40 25Q51 20 59 31L57 39H7Z" fill="'+far+'"/>';
   if(k===42){
    art+=puff(-3,7,.88,mid)+puff(26,6,.67,near)+puff(13,26,.62,near)
   }else{
    art+='<path d="M1 41Q5 32 19 33Q28 24 40 33Q50 26 63 38Q31 47 1 41Z" fill="'+mid+'"/>'+
     (k===40?puff(13,27,.61,near)+puff(-2,27,.46,near)+puff(38,25,.48,near):
      '<path d="M4 47Q14 38 35 41Q51 35 60 40Q42 47 4 47ZM19 53Q37 46 54 48Q44 53 19 53Z"/>')
   }
  }else if(k>=32){
   // 同一枚 SVG 既用于素材库，也用于选用、拖动时的浮动预览。
   const at=(x,y,s,r,shape)=>'<g transform="translate('+x+' '+y+') rotate('+r+') scale('+s+')">'+shape+'</g>';
   if(k===32){
    const goose='<path d="M-11-5Q-4-6 0 0Q5-6 11-5Q4-1 1 4L0 7L-1 4Z"/><path d="M-3 0L0 4L3 0L0 1Z" fill="#cc8743"/>';
    color='#ffd491';
    art=[[31,14,1.02],[18,28,.9],[46,28,.89],[10,43,.75],[55,43,.75],[31,50,.7]].map(([x,y,s])=>at(x,y,s,0,goose)).join('')
   }else if(k===33){
    const gull='<path d="M-18-5Q-6-7 0 1Q12-10 19-4Q9-3 2 5L-1 9L-3 4Z"/><path d="M-18-5L-11-3L-7 1Z M19-4L13-4L8-1Z" fill="#7ba4cb"/>';
    color='#f7ffff';
    art=at(20,20,1,-12,gull)+at(44,32,.85,9,gull)+at(21,46,.7,12,gull)+'<path d="M6 55q12-5 24 0t27-2" stroke="#77d4f2" stroke-width="2.5" fill="none"/>'
   }else if(k===34){
    const swift='<path d="M-4-3L-18-11L-11 0L-5 2L-8 14L0 7L6 14L4 2L14-2L19-13L5-4L2-7L-2-6Z"/><path fill="#ff9e7c" d="M-3-3L2-4L1 2Z"/><path fill="white" d="M-4 0L1 2L4 0L1 6Z"/>';
    color='#91b8ff';
    art=at(22,23,1,-28,swift)+at(48,34,.74,-14,swift)+at(27,49,.64,20,swift)
   }else if(k<38){
    const wing=(color)=>'<path fill="'+color+'" d="M0-3C-8-18-22-18-15-3Q-15 0-10 1C-18 10-7 16 0 5C7 16 18 10 10 1Q15 0 15-3C22-18 8-18 0-3Z"/><path fill="none" stroke="#352558" stroke-width="2" d="M0 7V-4L-4-10M0-4L4-10"/><path d="M-12-8L-4-2L-10-3ZM12-8L4-2L10-3Z" fill="#fffbef"/>';
    const colors=k===35?['#ffc854','#f39739','#ffe094']:k===36?['#7defff','#6698ff','#4cc2ec']:['#f587ef','#63e6fd','#ffcd5d'];
    art=at(20,20,1,-24,wing(colors[0]))+at(48,31,.82,23,wing(colors[1]))+at(23,47,.71,-12,wing(colors[2]))
   }else{
    const bee='<path d="M-9 0Q-18-15-6-13Q-2-13 0-6Q4-17 12-12Q15-5 8 0" fill="#a8f3ff"/><ellipse rx="14" ry="8" fill="#ffcc40"/><path d="M-7-6v12M1-8V8" stroke="#452545" stroke-width="4"/><circle cx="9" cy="-2" r="2" fill="#281a35"/>';
    if(k===38)art='<path stroke="#ffcf78" stroke-width="2" stroke-dasharray="3 4" fill="none" d="M7 31Q28 18 50 43Q32 58 14 45"/>'+at(19,19,1,-15,bee)+at(49,32,.83,26,bee)+at(22,49,.69,10,bee);
    else{
     const flower='<path d="M0-2C-9-12 10-12 2-2C14-9 14 10 3 1C9 14-9 14-2 2C-15 9-13-9 0-2" fill="#ff97bb"/><circle r="3" fill="#ffe592"/>';
     art='<circle cx="32" cy="32" r="21" fill="none" stroke="#62c796" stroke-width="4"/>'+[[32,11],[51,22],[51,42],[32,53],[12,42],[12,22]].map(([x,y])=>at(x,y,.91,20,flower)).join('')+at(32,34,.93,-21,bee)
    }
   }
  }else if(k===9){
   art='<circle cx="32" cy="32" r="16" fill="#ffcf48"/><circle cx="28" cy="28" r="9" fill="#fff486"/><path stroke="#ffb740" stroke-linecap="round" stroke-width="3" d="M32 4v6m0 44v6M4 32h6m44 0h6M12 12l4 4m32 32l4 4m0-40l-4 4M16 48l-4 4"/>';
  }else if(k<12){
   color=v===1?'#93bae5':'#ecf7ff';
   art='<g transform="translate(0 -8)">'+cloud+'</g>'+(v===1?'<path d="M32 26L22 44H31L26 60L44 38H35L40 26Z" fill="#ffda6e"/><path d="M16 39l-3 9m34-7l-4 10" stroke="#77d1ff" stroke-width="3"/>':'<path d="M17 38v15m-7-7h14m22-5v15m-7-7h14M30 54h4" stroke="white" stroke-width="3"/>');
  }else if(k<15){
   color=body;
   const wing='<path d="M31 29C18-2-8 12 14 33C-4 49 20 61 29 42Z"/><path d="M28 30L12 20L19 31Z" fill="#fffcde"/><circle fill="#282952" cx="19" cy="43" r="5"/><circle fill="#fff0bc" cx="19" cy="43" r="2"/>';
   art=wing+'<g transform="translate(64 0) scale(-1 1)">'+wing+'</g><path stroke="#e7edff" fill="none" stroke-width="2.5" d="M24 12Q32 14 32 32Q32 14 40 12M32 28V46"/>';
  }else if(k<18){
   color=['white','#ffcf95','#e5baff'][v];art=cloud;
  }else if(k<21){
   color=v?'#fffcf0':'#91cdf0';
   art=v===2?'<g transform="translate(18 0) scale(.55)">'+bird+'</g><g transform="translate(0 27) scale(.5)">'+bird+'</g><g transform="translate(31 33) scale(.46)">'+bird+'</g>':bird;
  }else if(k<24){
   color='#ff6928';
   const scale=[.62,.81,1][v];
   art='<g transform="translate(32 59) scale('+scale+') translate(-32 -59)">'+
    '<ellipse cx="32" cy="51" rx="29" ry="6" fill="#bd411d"/><path d="M16 47Q4 39 11 22Q12 30 18 30C12 16 33 14 29 2Q43 11 39 25Q49 23 46 14Q61 32 49 46Z"/>'+
    '<path fill="#ffbf35" d="M20 47Q12 38 21 29L26 35Q24 24 32 16Q31 24 40 32L46 26Q53 40 44 47Z"/><path fill="#fff3a0" d="M24 46L30 28Q39 36 40 46Z"/>'+
    '<path stroke="#853b21" stroke-width="9" stroke-linecap="round" d="M10 45L51 54M12 55L54 45"/><path stroke="#e98b43" stroke-width="2" stroke-linecap="round" d="M10 43L31 48M13 53L53 43"/>'+
    '<g fill="#ffd27d"><circle cx="11" cy="55" r="4"/><circle cx="52" cy="54" r="4"/><circle cx="19" cy="14" r="2"/><circle cx="43" cy="7" r="1.5"/></g></g>';
  }else{
   const high=k>=27,scale=[.62,.81,1][v];
   color=high?'#ff6516':'#ef3622';
   art='<g transform="translate(32 59) scale('+scale+') translate(-32 -59)">'+
    (high?'<path d="M9 44Q3 33 14 18Q13 31 20 29C16 14 34 13 31 1Q43 9 40 26Q50 24 49 13Q64 35 52 46Z"/><path fill="#ffdf58" d="M15 42Q13 36 17 31L23 35Q22 25 34 15Q33 29 42 34L48 27Q54 34 49 44Z"/>':
     '<path d="M9 44Q7 34 17 31Q17 36 20 37Q22 32 22 23Q30 28 30 35Q44 30 41 23Q49 29 46 37L53 33L54 45Z"/>')+
    '<ellipse cx="32" cy="51" rx="30" ry="7" fill="#a42b1c"/><path d="M4 45L14 36L28 37L36 33L55 38L61 51L39 56L10 53Z" fill="#ffb62d"/>'+
    '<path stroke="#ff6315" stroke-width="1.5" fill="#39272c" d="M4 45L13 37L25 39L19 51L7 50ZM31 37L39 34L54 38L49 47L38 46ZM19 52L23 42L34 40L41 51L34 57ZM42 54L42 48L55 42L61 51Z"/>'+
    '<path fill="none" stroke="#ff8526" stroke-width="2" d="M13 38L15 43L12 48M27 42L32 47L29 49L34 56M43 35L40 41L46 46"/>'+
    '<g fill="#ffe77e"><circle cx="10" cy="16" r="1.5"/><circle cx="22" cy="11" r="2"/><circle cx="42" cy="19" r="1.4"/></g></g>';
  }
  i.innerHTML='<svg viewBox="0 0 64 64" style="fill:'+color+';stroke:none">'+art+'</svg>';
  return i
 }
 let bar,active=0;
 function apply(){
  if(!bar)return;
  const list=el('props');
  let count=0;
  const buttons=[...list.children];
  const selected=new Set();
  buttons.forEach(b=>{
   const category=kind(+b.dataset.accent);
   b.hidden=category!==active;
   if(b.classList.contains('sel')){count++;selected.add(category)}
  });
  [...bar.children].forEach((b,j)=>{
   const on=j===active;
   b.classList.toggle('sel',on);b.setAttribute('aria-pressed',String(on));
   b.classList.toggle('hasProp',selected.has(j))
  });
  list.hidden=list.nextElementSibling.hidden=el('clearProps').hidden=active===5;
  el('clearProps').textContent='清空 '+count+'/9';
  el('festBox').hidden=active!==0;
  el('fxBox').hidden=active!==5;
 }
 function bind(){
  const panel=el('friends');
  if(!panel||bar)return;
  bar=document.createElement('div');bar.id='propKinds';bar.setAttribute('role','group');bar.setAttribute('aria-label','点缀分类');
  el('props').before(bar);
  panel.append(el('festBox'),el('fxBox'));
  groups.forEach((name,j)=>{
   const b=document.createElement('button');b.type='button';b.textContent=name;
   b.onclick=()=>{active=j;apply()};bar.append(b)
  });
  apply()
 }
 return {names,bounds,icon,bind,apply,groups,custom,kind}
})();
const foldPaths={
 quietBox:'M20.6 15.3A9 9 0 0 1 8.7 3.4a9 9 0 1 0 11.9 11.9ZM15 4h5l-5 6h5',
 autoBox:'M21 12a9 9 0 1 1-3-6.7M18 1v5h-5M10 8l6 4-6 4Z',
 screenBox:'M3 4h18v13H3ZM12 17v4m-5 0h10M7 10.5h2m6 0h2M12 8v5',
 volumeBox:'M3 7h7m4 0h7M3 17h11m4 0h3M12 4v6M16 14v6',
 displayBox:'M4 4h16a2 2 0 0 1 2 2v10a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2ZM12 18v3m-4 0h8M7 9h3m-3 4h8',
 alarmBox:'M20 13a8 8 0 1 1-16 0 8 8 0 0 1 16 0ZM12 9v4l3 2M3 6l4-3m10 0 4 3M7 19l-2 3m12-3 2 3',
 friends:'M5 3h14a2 2 0 0 1 2 2v14a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2ZM3 17l5-5 4 4 4-5 5 6M10 8a1.5 1.5 0 1 1-3 0 1.5 1.5 0 0 1 3 0Z',
 notes:'M5 3h14q3 0 3 3v9q0 3-3 3h-7l-5 4v-4H5q-3 0-3-3V6q0-3 3-3Z M12 14l-3.7-3.6C6.3 8 10 5.7 12 8.5c2-2.8 5.7-.5 3.7 1.9Z',
 soundBox:'M3 9h4l5-4v14l-5-4H3z M16 9q3 3 0 6 M19 6q6 6 0 12'
};
// 实机和离线试玩共用。取消、Esc、返回键都不会执行变更。
window.confirmAccess=(locked,submit,demo=false)=>{
 if(document.getElementById('accessPrompt'))return;
 const action=locked?'关闭':'开启',title=action+'六位访问码？';
 const hint=(locked?'关闭后，同一网络中的设备无需访问码即可控制盒子。':
  '开启后，需要输入设备屏幕上的六位访问码。每次重启都会更换，请确认能看到屏幕。')+
  (demo?' 此操作仅影响本地试玩。':'');
 const modal=document.createElement('dialog');
 if(!modal.showModal){if(confirm(title+'\n'+hint))submit();return}
 modal.id='accessPrompt';
 modal.setAttribute('aria-labelledby','accessTitle');
 modal.setAttribute('aria-describedby','accessHint');
 modal.innerHTML='<h2 id="accessTitle"></h2><p id="accessHint"></p><div class="row">'+
  '<button type="button" id="accessCancel" autofocus>取消</button>'+
  '<button type="button" class="primary" id="accessConfirm">确认'+action+'</button></div>';
 modal.querySelector('h2').textContent=title;
 modal.querySelector('p').textContent=hint;
 modal.onclose=()=>modal.remove();
 modal.querySelector('#accessCancel').onclick=()=>modal.close();
 modal.querySelector('#accessConfirm').onclick=()=>{if(modal.open){modal.close();submit()}};
 document.body.append(modal);
 modal.showModal()
};
// 收起页尾内容前先保住当前滚动范围，避免浏览器把标题推离鼠标或手指。
// 向上滚动时逐步收回临时留白，切换标签或改变窗口尺寸时释放。
function keepFoldPosition(pane){
 const dialog=pane.closest('dialog');
 let pinned;
 function reset(){
  release();
  if(dialog){dialog.style.marginTop='';dialog.style.maxHeight=''}
 }
 dialog?.addEventListener('close',reset);
 function release(){
  if(pinned){pinned.style.minHeight='';pinned=null}
 }
 function floor(){
  const css=getComputedStyle(pane);
  return Math.ceil(pane.scrollTop+pane.clientHeight-parseFloat(css.paddingTop)-parseFloat(css.paddingBottom))
 }
 pane.addEventListener('scroll',()=>{
  if(!pinned)return;
  if(!pane.scrollTop||pinned.hidden){release();return}
  const limit=floor();
  if(limit<parseFloat(pinned.style.minHeight))pinned.style.minHeight=limit+'px'
 },{passive:true});
 window.addEventListener('resize',reset);
 pane.addEventListener('click',event=>{
  const head=event.target.closest('summary,button[aria-expanded]'),section=head?.closest('#pane>section,#noteList');
  if(!section)return;
  // 短留言列表展开“更多”时，避免居中的对话框因高度变化而整体上移。
  if(dialog&&!dialog.style.marginTop){
   dialog.style.marginTop=dialog.getBoundingClientRect().top+'px';
   dialog.style.maxHeight='calc(95vh - '+dialog.style.marginTop+')'
  }
  const top=head.getBoundingClientRect().top;
  if(pinned!==section)release();
  pinned=section;
  pinned.style.minHeight=floor()+'px';
  requestAnimationFrame(()=>{
   if(pinned===section&&head.isConnected&&!section.hidden)
    pane.scrollTop+=head.getBoundingClientRect().top-top
  })
 },true)
}
// 仅初始化一次，换玩法或操作面板内容时不重置收起状态。
window.setupFolds=()=>{
 for(const id of ['pane','noteBody'])keepFoldPosition(document.getElementById(id));
 window.sceneAccents.bind();
 // 预览仅在当前页面收起。先改变布局，再通知实机流或本地动画暂停、恢复。
 const preview=document.getElementById('previewFold');
 preview.onclick=()=>{
  if(document.getElementById('cinema').open)return;
  const folded=document.body.classList.toggle('previewFolded');
  document.getElementById('stage').hidden=folded;
  preview.setAttribute('aria-expanded',String(!folded));
  preview.title=folded?'展开预览':'收起预览';
  preview.setAttribute('aria-label',preview.title);
  window.dispatchEvent(new CustomEvent('previewfold',{detail:{folded}}))
 };
 for(const [id,path] of Object.entries(foldPaths)){
  const group=document.getElementById(id);
  if(!group)continue;
  const head=group.firstElementChild,title=head.firstElementChild;
  const toggle=document.createElement('button'),body=document.createElement('div');
  head.classList.add('foldHead');
  body.className='foldBody';body.id=id+'Content';
  while(head.nextSibling)body.append(head.nextSibling);
  group.append(body);
  toggle.type='button';toggle.className='panelFold';
  toggle.setAttribute('aria-controls',body.id);
  toggle.innerHTML=svg(path);
  toggle.append(title.textContent.trim());
  title.replaceChildren(toggle);
  const storage='cyberbox.fold.'+id;
  function fold(closed){
   body.hidden=closed;
   group.classList.toggle('folded',closed);
   toggle.setAttribute('aria-expanded',String(!closed))
  }
  let closed=false;
  try{closed=localStorage.getItem(storage)==='1'}catch{}
  fold(closed);
  toggle.onclick=()=>{
   fold(!body.hidden);
   try{localStorage.setItem(storage,body.hidden?'1':'0')}catch{}
  }
 }
};
window.modeIcons=Object.fromEntries(Object.entries(paths).map(([k,a])=>[k,a.map(svg)]))
})();
