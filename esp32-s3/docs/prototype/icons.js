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
const foldPaths={
 autoBox:'M21 12a9 9 0 1 1-3-6.7M18 1v5h-5M10 8l6 4-6 4Z',
 screenBox:'M3 4h18v13H3ZM12 17v4m-5 0h10M7 10.5h2m6 0h2M12 8v5',
 volumeBox:'M3 7h7m4 0h7M3 17h11m4 0h3M12 4v6M16 14v6',
 displayBox:'M4 4h16a2 2 0 0 1 2 2v10a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2ZM12 18v3m-4 0h8M7 9h3m-3 4h8',
 alarmBox:'M20 13a8 8 0 1 1-16 0 8 8 0 0 1 16 0ZM12 9v4l3 2M3 6l4-3m10 0 4 3M7 19l-2 3m12-3 2 3',
 friends:'M5 3h14a2 2 0 0 1 2 2v14a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2ZM3 17l5-5 4 4 4-5 5 6M10 8a1.5 1.5 0 1 1-3 0 1.5 1.5 0 0 1 3 0Z',
 fxBox:'M12 8V3m0 18v-7M9 9 5 5m10 4 4-4M8 12H3m13 0h5M9 15l-4 4m10-4 4 4',
 festBox:'M4 8h16a1 1 0 0 1 1 1v3H3V9a1 1 0 0 1 1-1ZM5 12v9h14v-9M12 8v13M12 8C12 1 5 2 6 6q0 2 6 2Zm0 0C12 1 19 2 18 6q0 2-6 2Z',
 notes:'M5 3h14q3 0 3 3v9q0 3-3 3h-7l-5 4v-4H5q-3 0-3-3V6q0-3 3-3Z M12 14l-3.7-3.6C6.3 8 10 5.7 12 8.5c2-2.8 5.7-.5 3.7 1.9Z',
 soundBox:'M3 9h4l5-4v14l-5-4H3z M16 9q3 3 0 6 M19 6q6 6 0 12'
};
// 仅初始化一次，换玩法或操作面板内容时不重置收起状态。
window.setupFolds=()=>{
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
