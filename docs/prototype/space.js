// 仅用于辨认星形，所展示的星座依次放大到可读尺寸，与当地实时天象无关。
// 依据 Yale Bright Star Catalogue 第 5 修订版 J2000 赤经、赤纬选星，
// 用星群中心切平面投影、转向和等比缩放得到相对位置，按相对视星等分档。
// 数据来源 https://github.com/brettonw/YaleBrightStarCatalog 中的 bsc5-orig.json
// 线段为本项目的记忆辅助图，部分只画代表星群，不表示 IAU 星座边界。
(()=>{
'use strict';
const raw=[
 ['白羊座','Aries','三颗较亮的星在一端弯成小钩'],
 ['金牛座','Taurus','从 V 形牛脸向外找两根长角'],
 ['双子座','Gemini','北河二与北河三并排，像双子的头'],
 ['巨蟹座','Cancer','找倒 Y 形交点附近的蜂巢星团'],
 ['狮子座','Leo','镰刀形的狮头，三角形的后身'],
 ['室女座','Virgo','从麦穗上的亮星角宿一认起'],
 ['天秤座','Libra','先找三角形，再看两侧垂下的秤盘'],
 ['天蝎座','Scorpius','红色心宿二下方，蝎尾卷成钩'],
 ['人马座','Sagittarius','像一把茶壶，试着找壶嘴和壶盖'],
 ['摩羯座','Capricornus','连起几颗主星，像倒悬的宽三角'],
 ['宝瓶座','Aquarius','一小组 Y 形星点，标出水瓶口'],
 ['双鱼座','Pisces','从小环出发，沿两条星链找交点'],
 ['猎户座','Orion','腰带上的三颗星，几乎排成一线'],
 ['大熊座','Ursa Major','北斗七星勾出大熊的后身和尾巴'],
 ['小熊座','Ursa Minor','小北斗的勺柄末端就是北极星'],
 ['仙后座','Cassiopeia','五颗亮星连起来像字母 W'],
 ['天鹅座','Cygnus','长颈和展开的双翼组成北十字'],
 ['天琴座','Lyra','织女星旁边，有个小平行四边形'],
 ['天鹰座','Aquila','牛郎星两侧各有一颗较暗的星'],
 ['仙王座','Cepheus','像一座有尖屋顶的小房子'],
 ['飞马座','Pegasus','秋季四边形有一角属于仙女座'],
 ['大犬座','Canis Major','天狼星是夜空中最亮的恒星'],
 ['御夫座','Auriga','从五车二出发，沿星点找五边形'],
 ['北冕座','Corona Borealis','弧形的小皇冠，最亮的星是贯索四'],
 ['天龙座','Draco','龙首是小四边形，长尾绕个弯'],
 ['鹿豹座','Camelopardalis','顺着长颈找两条分开的腿'],
 ['天猫座','Lynx','从一端的亮星沿折线找猫尾'],
 ['英仙座','Perseus','中间的亮星分出两条长腿'],
 ['蝎虎座','Lacerta','数数蜥蜴的长尾拐了几次弯'],
 ['猎犬座','Canes Venatici','从最亮一颗向两边找折角'],
 ['仙女座','Andromeda','从飞马方框的一角向外找星链'],
 ['小狮座','Leo Minor','从最亮一角勾出小狮的后背'],
 ['三角座','Triangulum','两颗邻星连到远处的尖角'],
 ['牧夫座','Boötes','大角星点亮风筝的下端'],
 ['武仙座','Hercules','中央四边形向外伸出四肢'],
 ['狐狸座','Vulpecula','狐狸两端各翘起一小截'],
 ['后发座','Coma Berenices','三颗主星像一把弯梳子'],
 ['天箭座','Sagitta','两岔箭羽接在同一根箭杆上'],
 ['海豚座','Delphinus','小菱形拖着一截弯尾巴'],
 ['小马座','Equuleus','四颗星勾出窄长的马脸'],
 ['巨蛇座','Serpens','蛇头和蛇尾隔着蛇夫座'],
 ['小犬座','Canis Minor','南河三和南河二一明一暗'],
 ['六分仪座','Sextans','两臂在最亮的星上张开'],
 ['麒麟座','Monoceros','额头上的独角朝上挑起'],
 ['鲸鱼座','Cetus','小头和大身由一串星连接'],
 ['盾牌座','Scutum','盾顶较窄，盾底收成尖角'],
 ['蛇夫座','Ophiuchus','宽肩巨人头顶亮着一颗星'],
 ['长蛇座','Hydra','从一串折角找到长长的蛇尾'],
 ['波江座','Eridanus','沿着两道河湾找到明亮的水委一'],
 ['巨爵座','Crater','四颗星托起向外张开的杯口'],
 ['天兔座','Lepus','从两只竖耳找到兔子的后腿'],
 ['乌鸦座','Corvus','四边形的一角伸出短短的喙'],
 ['船尾座','Puppis','星链细长的一端连着船尾'],
 ['罗盘座','Pyxis','沿着长针找靠近一端的亮星'],
 ['南鱼座','Piscis Austrinus','亮星北落师门点在鱼嘴'],
 ['天炉座','Fornax','炉火最亮的一点落在边缘'],
 ['玉夫座','Sculptor','勾出弯起的手臂和小锤'],
 ['唧筒座','Antlia','顺着折线找细长的气筒'],
 ['天鸽座','Columba','双翼张开，中央垂下长尾'],
 ['雕具座','Caelum','看刻刀在刀柄处折出小角'],
 ['显微镜座','Microscopium','从弯镜筒顺着支架摸到底座'],
 ['南冕座','Corona Australis','南天的小皇冠弯成半圈'],
 ['豺狼座','Lupus','狼首朝前，两条腿伸向下方'],
 ['天鹤座','Grus','从细长的鹤颈找到展开的翅膀'],
 ['半人马座','Centaurus','两颗亮星并排在前腿附近'],
 ['凤凰座','Phoenix','双翼之间垂下一束长尾羽'],
 ['船帆座','Vela','船帆的上缘高高鼓起'],
 ['矩尺座','Norma','小四边形一角伸出一把长尺'],
 ['望远镜座','Telescopium','瞄准镜筒前端的三颗星'],
 ['天坛座','Ara','在坛座上找出一束火焰'],
 ['绘架座','Pictor','细长的架脚伸向同一个角'],
 ['时钟座','Horologium','从长针尽头绕回钟摆'],
 ['印第安座','Indus','亮星在折角，两侧隔得很远'],
 ['南十字座','Crux','两条星线相交，长轴指向南天极'],
 ['船底座','Carina','最亮的老人星在船的一端'],
 ['圆规座','Circinus','两条长腿在最亮的星处相接'],
 ['网罟座','Reticulum','斜着的小菱形像一张渔网'],
 ['剑鱼座','Dorado','剑形长吻和三角尾一前一后'],
 ['杜鹃座','Tucana','长嘴伸出，背部弓成一条弧'],
 ['孔雀座','Pavo','鸟首一颗亮星，身后展开扇尾'],
 ['南三角座','Triangulum Australe','三个亮角撑起宽阔的三角'],
 ['苍蝇座','Musca','先看小菱形，再找两侧的翅膀'],
 ['飞鱼座','Volans','两个小星环在鱼鳍相接'],
 ['水蛇座','Hydrus','比长蛇短，星链像一道弯钩'],
 ['天燕座','Apus','长尾连着一个小三角'],
 ['山案座','Mensa','两颗星连成山顶的平台'],
 ['蝘蜓座','Chamaeleon','长尾连着小小的蜥蜴头'],
 ['南极座','Octans','狭长三角靠近南天极']
];
// 坐标按 x、y、亮度保存。a、b 等对应点序，空格分隔不相连的笔画。
const figures=[[[[0,44,3],[209,0,5],[250,35,4],[254,56,2]],"abcd"],[[[44,0,4],[224,135,2],[243,157,2],[254,183,2],[224,181,3],[200,172,5],[0,102,3]],"abcdefg"],[[[33,0,4],[94,23,2],[169,85,3],[230,114,3],[254,112,3],[1,46,5],[0,91,3],[68,124,3],[113,142,2],[192,192,4],[54,52,2],[26,62,2],[215,143,2]],"abcde fghij kbgl dm"],[[[39,0,5],[49,96,4],[44,138,5],[135,254,5],[0,219,4]],"abcd ce"],[[[254,18,3],[239,0,3],[193,25,3],[187,55,4],[214,81,3],[213,122,5],[76,91,3],[0,93,4],[79,47,4]],"abcdefghid ig"],[[[254,28,2],[245,60,3],[195,77,2],[160,82,2],[88,147,5],[114,109,2],[0,114,2],[137,50,3],[126,0,3],[73,76,3]],"abcdefg dhi hj"],[[[95,198,4],[137,85,5],[60,0,5],[4,68,4],[4,233,4],[0,254,4]],"abcdb def"],[[[237,0,3],[247,33,4],[245,72,3],[191,62,3],[170,70,5],[153,89,3],[119,154,4],[116,194,3],[110,241,2],[76,252,3],[25,254,4],[0,226,3],[9,212,4],[26,189,4],[32,190,3]],"abc bdefghijklmno"],[[[254,99,4],[192,85,4],[165,0,4],[90,30,4],[48,17,5],[0,46,4],[20,87,4],[176,171,5]],"abcdefghbdg ah fd"],[[[254,0,4],[244,26,5],[169,146,4],[154,165,4],[61,114,4],[20,48,4],[0,43,5],[116,52,4]],"abcdefgha bh"],[[[254,78,4],[174,47,5],[117,11,5],[90,18,4],[78,9,4],[67,10,4],[84,0,3],[39,60,4],[2,50,4],[0,71,4],[36,116,5]],"abcdef eg fhijk"],[[[215,148,5],[235,143,4],[254,162,5],[238,175,4],[213,172,4],[185,141,5],[112,138,4],[91,136,4],[51,146,4],[34,150,4],[14,163,4],[0,166,4],[28,127,4],[51,91,5],[78,36,4],[70,18,4],[81,0,4]],"abcdeafghijklmnopqn"],[[[0,33,5],[96,47,4],[74,132,3],[131,235,5],[24,254,3],[46,153,3],[61,144,3],[64,0,2]],"abcdefa fgc bha"],[[[0,20,5],[64,0,5],[104,15,5],[155,30,4],[171,71,4],[249,62,4],[254,9,5]],"abcdefgd"],[[[254,9,5],[198,0,3],[133,4,3],[76,45,3],[45,21,2],[0,84,4],[41,102,5]],"abcdefgd"],[[[254,0,5],[206,81,5],[139,23,5],[76,52,5],[0,0,4]],"abcde"],[[[85,73,5],[120,128,4],[174,182,2],[239,254,3],[190,75,3],[66,192,4],[0,225,3],[210,0,3]],"abcd ebfg he"],[[[185,0,5],[122,50,1],[41,80,1],[0,254,2],[78,227,2]],"abcdeb ac"],[[[85,46,3],[70,69,5],[55,102,2],[154,146,3],[220,254,2],[219,0,3],[0,198,3]],"abc bde fdg"],[[[98,237,5],[120,138,4],[80,0,4],[11,138,4],[0,254,4]],"abcdea bd"],[[[119,17,5],[116,104,5],[0,98,4],[20,0,5],[140,41,4],[146,48,3],[207,33,3],[155,134,4],[210,165,4],[254,137,5]],"abcda aefg bhij"],[[[212,38,2],[132,17,5],[68,123,1],[51,162,2],[84,200,2],[112,254,1],[64,0,1],[0,208,1]],"abcdef bg dh"],[[[119,0,5],[9,13,3],[0,125,3],[98,254,4],[186,183,3]],"abcdea"],[[[231,0,3],[254,89,4],[182,163,5],[115,164,3],[58,159,3],[2,115,3],[0,2,2]],"abcdefg"],[[[37,254,5],[68,252,4],[68,231,1],[48,216,3],[11,204,1],[0,182,1],[11,119,4],[2,90,2],[55,98,3],[75,107,1],[75,132,1],[93,156,3],[132,183,4],[156,200,2],[188,186,3],[227,115,3],[236,38,2],[252,0,2]],"abcdaefghijklmnopqr"],[[[172,0,4],[109,82,5],[100,163,5],[12,166,3],[64,203,3],[116,254,4],[0,82,3]],"abcde cf dg"],[[[0,237,5],[8,216,4],[63,161,2],[110,169,3],[132,95,2],[193,110,3],[214,20,3],[254,0,3]],"abcdefgh"],[[[120,0,2],[102,27,3],[72,67,5],[39,88,3],[33,143,2],[6,168,3],[0,212,1],[7,254,3],[100,119,2],[105,159,4],[112,181,2]],"abcdefgh cijk"],[[[51,0,4],[30,34,5],[35,80,4],[60,100,4],[0,139,4],[31,160,4],[1,231,3],[82,254,4]],"abcdefgh"],[[[0,104,2],[85,21,2],[170,68,5],[254,0,3]],"abcd"],[[[241,196,5],[169,184,3],[102,137,5],[51,75,2],[0,59,5],[129,107,2],[104,17,1],[56,0,3],[154,254,2]],"abcde cfgh bi"],[[[0,39,5],[84,4,4],[149,26,4],[46,77,4],[254,0,4]],"abcda ce"],[[[77,0,5],[244,254,4],[0,53,3]],"abca"],[[[124,201,5],[59,127,1],[0,65,1],[31,0,1],[85,21,1],[87,96,1],[171,206,1],[66,254,1]],"abcdefb ag ah"],[[[179,118,5],[172,62,4],[123,80,4],[148,125,3],[205,195,5],[222,211,3],[198,0,3],[124,173,4],[125,254,4],[70,149,4],[52,136,4],[35,138,3],[0,189,3],[60,74,3],[90,8,3]],"abcda aef bg dhi hjklm cno"],[[[254,70,4],[218,34,5],[152,43,5],[132,1,5],[94,0,5],[31,74,4],[0,3,5]],"abcdefg"],[[[60,252,4],[0,7,5],[229,0,5],[254,55,4]],"abcd"],[[[0,0,2],[64,22,5],[179,64,4],[254,86,4],[245,109,4]],"abcd ce"],[[[115,81,5],[89,12,5],[0,0,4],[40,56,4],[162,163,2],[172,254,4]],"abcdaef"],[[[91,254,5],[161,0,4],[108,7,4],[0,173,3]],"abcda"],[[[239,14,3],[235,0,3],[226,13,3],[254,38,3],[243,59,5],[235,69,3],[236,109,4],[123,157,2],[102,170,4],[72,111,2],[46,106,4],[0,68,2]],"abcadefg hijkl"],[[[0,254,5],[207,44,1],[190,0,1]],"abc"],[[[254,210,4],[151,0,5],[0,7,4],[6,64,4],[46,100,3]],"abcde"],[[[254,145,5],[223,152,4],[181,67,4],[127,93,5],[62,174,5],[17,101,4],[0,116,4],[234,47,4],[196,0,4]],"abcdefg hci"],[[[0,38,4],[4,7,1],[28,0,1],[30,43,3],[36,62,2],[67,82,3],[110,128,2],[153,115,3],[176,128,3],[254,122,3],[213,179,5],[121,163,3]],"abcda defghijklg"],[[[0,0,4],[77,90,5],[114,254,4],[32,111,4]],"abcda"],[[[13,0,5],[68,19,3],[108,64,2],[132,98,4],[98,138,4],[50,168,4],[0,48,4],[34,224,3],[28,254,1]],"abcdefga fhi"],[[[254,1,2],[240,0,3],[226,10,2],[207,19,2],[214,42,5],[196,58,2],[184,50,2],[173,62,2],[157,60,3],[131,105,3],[120,113,1],[59,92,3],[30,112,3],[0,129,1]],"abcdefghijklmn"],[[[1,29,1],[0,11,1],[36,0,1],[65,14,1],[82,44,1],[98,27,1],[150,24,1],[139,90,1],[122,81,1],[94,87,1],[49,123,1],[67,135,1],[137,164,1],[153,164,1],[158,201,1],[162,220,1],[176,224,1],[180,254,5]],"abcdefghijklmnopqr"],[[[86,0,3],[143,20,3],[167,94,5],[254,163,4],[199,248,4],[141,149,4],[52,163,3],[0,141,2]],"abcdefc fgh"],[[[199,4,2],[227,58,4],[143,85,5],[161,137,5],[254,168,4],[227,0,2],[82,33,3],[41,22,3],[0,37,2],[66,140,3],[94,167,3]],"abcde fb cghi djk"],[[[133,31,5],[29,0,4],[0,213,5],[172,189,4],[183,254,3]],"abcda de"],[[[0,0,2],[5,41,4],[39,44,3],[49,76,2],[93,142,4],[21,166,5],[73,191,3],[122,254,4],[148,197,4]],"abcdefghie"],[[[164,254,5],[146,196,5],[106,48,4],[0,0,4]],"abcd"],[[[0,46,5],[59,0,1],[203,24,1],[168,90,1],[94,86,1],[22,98,1],[9,93,1],[254,103,1],[247,68,1]],"abcdefga dhi"],[[[0,17,5],[88,72,4],[254,23,4],[144,0,3]],"abcd"],[[[0,49,3],[75,12,5],[132,39,4],[160,57,3],[224,84,5],[254,43,5],[203,0,5]],"abcdefg"],[[[0,96,4],[80,0,5],[167,68,3],[254,73,5],[252,14,2]],"abcde"],[[[254,29,1],[200,36,3],[168,8,5],[123,40,4],[98,31,2],[24,31,2],[0,0,3],[95,174,3]],"abcdefg dh"],[[[0,0,5],[122,42,4],[129,169,5],[174,254,4]],"abcd"],[[[5,0,5],[81,1,5],[131,35,5],[128,254,4],[58,197,4],[0,186,5]],"abcdef"],[[[82,1,4],[24,0,4],[3,32,5],[0,85,5],[13,128,4],[51,187,4],[147,247,3],[254,202,4]],"abcdefgh"],[[[254,170,3],[202,179,5],[170,121,4],[116,87,4],[83,95,4],[19,64,3],[0,45,2],[37,0,2],[136,192,2],[134,235,3],[113,139,3]],"abcdefg eh cij dk"],[[[237,0,3],[194,33,1],[162,61,1],[120,96,1],[82,153,4],[70,227,2],[40,254,1],[179,155,5],[0,133,2]],"abcdefg dh ei"],[[[62,213,5],[98,204,4],[102,92,1],[109,51,1],[79,0,2],[37,55,1],[0,62,1],[158,3,1],[124,144,1],[205,114,2],[246,141,1],[241,254,1]],"abcde cfg dh cijkl"],[[[254,18,1],[185,39,3],[158,0,5],[84,44,4],[41,13,3],[0,51,2],[43,72,3],[85,132,3],[122,154,2],[144,66,1]],"abcdef dghijd"],[[[254,82,5],[159,30,4],[118,0,2],[0,107,4],[85,141,2],[134,143,4],[187,143,5]],"abcdefga"],[[[26,100,5],[0,49,4],[71,0,4],[80,82,4],[47,190,4],[74,254,4]],"abcda aef"],[[[254,5,3],[208,0,5],[197,52,4],[116,114,3],[56,142,3],[0,183,2],[11,39,3]],"abcdef dg"],[[[0,16,4],[84,46,1],[126,0,5],[150,128,5],[235,142,5],[238,78,3],[254,214,4],[135,245,4],[150,147,4]],"abcdef eg hid"],[[[0,254,5],[164,0,4],[153,112,3],[238,117,1]],"abc ad cd"],[[[0,0,5],[205,90,3],[205,137,3],[163,200,3],[169,254,3],[223,211,3]],"abcdef"],[[[254,0,5],[111,121,3],[0,164,3],[181,224,4],[155,147,2]],"abcdea"],[[[88,0,4],[111,254,5],[0,112,5],[176,72,3]],"ab cd"],[[[254,37,5],[159,0,1],[126,42,1],[77,39,1],[85,113,1],[49,122,1],[15,91,1],[0,61,1]],"abcdefgh"],[[[29,0,4],[186,254,5],[0,22,3]],"abc"],[[[0,0,3],[102,95,3],[169,254,4],[18,145,5]],"abcda"],[[[191,0,3],[139,53,5],[64,91,3],[12,179,4],[0,236,3],[54,254,3]],"abcdefd"],[[[254,45,5],[166,0,3],[55,64,3],[74,86,3],[102,91,2],[224,98,2],[0,64,1]],"abcdefa cg"],[[[52,0,5],[48,110,3],[89,102,2],[184,62,1],[254,116,2],[171,166,2],[104,177,2],[0,117,1],[168,117,1]],"abcdefgbh if ci"],[[[0,190,5],[154,0,4],[254,175,3]],"abca"],[[[0,28,2],[80,26,4],[159,23,3],[105,56,5],[116,144,3],[47,131,4],[254,0,3]],"abcdefb cg"],[[[0,21,5],[88,0,5],[133,59,4],[70,107,3],[250,53,5],[254,118,5],[182,159,5]],"abcda cefgc"],[[[126,0,5],[85,103,3],[60,98,3],[0,201,4],[57,200,2],[176,254,5]],"abcdef"],[[[231,64,5],[55,38,4],[0,0,4],[31,50,5],[254,155,3]],"abcdb ae"],[[[0,188,5],[131,254,5],[250,187,4],[242,0,5]],"abcd"],[[[254,0,5],[212,28,3],[152,54,3],[96,1,5],[7,17,4],[0,47,5],[90,44,4]],"abcdef fgc"],[[[30,0,5],[0,90,4],[196,254,4]],"abca"]];
const familiar={5:'处女座',8:'射手座',10:'水瓶座'};
const cards=raw.map(([name,en,tip],i)=>({name,en,tip,alias:familiar[i]||''})),names=cards.map(o=>o.name);
const {min,max,sin,cos,PI}=Math,T=2*PI;
const tones=['#91cbff','#ffc269','#74efcb'],clamp=x=>max(0,min(x,1));
const maps=figures.map(([dots,paths])=>{
 const width=max(...dots.map(p=>p[0])),height=max(...dots.map(p=>p[1]));
 const edges=[];
 for(const line of paths.split(' ')){
  for(let j=1;j<line.length;j++)edges.push([line.charCodeAt(j-1)-97,line.charCodeAt(j)-97])
 }
 // 以距离分配描线时间，短边不会拖慢光点，跨笔画时不会连出额外斜线。
 let length=0;
 for(const e of edges){
  const [a,b]=e;
  const distance=Math.hypot(dots[a][0]-dots[b][0],dots[a][1]-dots[b][1]);
  e.push(length,distance);length+=distance
 }
 const main=dots.map((d,i)=>i).sort((a,b)=>dots[b][2]-dots[a][2]).slice(0,dots.length>7?3:2);
 return {dots,width,height,edges,length,main}
});
function circle(c,x,y,r,col){c.fillStyle=col;c.beginPath();c.arc(x,y,r,0,T);c.fill()}
function line(c,x,y,u,w,col,size){
 c.strokeStyle=col;c.lineWidth=size;c.beginPath();c.moveTo(x,y);c.lineTo(u,w);c.stroke()
}
const flares={};
function glint(c,x,y,r,col){
 let a=flares[col];
 if(!a){
  a=flares[col]=document.createElement('canvas');a.width=a.height=100;
  const g=a.getContext('2d'),light=g.createRadialGradient(50,50,0,50,50,50);
  for(const [k,z] of [[0,'ff'],[.09,'c9'],[.25,'50'],[.52,'17'],[1,'00']])light.addColorStop(k,col+z);
  g.fillStyle=light;g.fillRect(0,0,100,100)
 }
 c.drawImage(a,x-r,y-r,2*r,2*r)
}
function star(c,x,y,r,col,spike,halo=7.2){
 glint(c,x,y,r*halo,col);
 if(spike){
  c.beginPath();
  for(let i=0;i<8;i++){
   const z=r*(i%2?.51:i%4===0?2.85:4.2);
   c.lineTo(x+cos(i*PI/4)*z,y+sin(i*PI/4)*z)
  }
  c.closePath();c.fillStyle='#eff9ffda';c.fill()
 }
 circle(c,x,y,r,'#ffffff')
}
const blank=()=>document.createElement('canvas');
let still;
const flicker=[];
function field(c,t){
 if(!still){
  still=blank();still.width=still.height=480;
  const g=still.getContext('2d');
  g.fillStyle='#000';g.fillRect(0,0,480,480);
  let seed=7381;
  const rnd=()=>((seed=Math.imul(1664525,seed)+1013904223>>>0)/4294967296);
  for(let i=0;i<2070;i++){
   const x=rnd()*480, y=i<1150?rnd()*480:315-.42*x+(rnd()+rnd()+rnd()-1.5)*109;
   const r=.27+rnd()**4*.69, shade=['#fff7ea','#9fc3f7','#aac8fd','#cee8ff','#f3eeff'][i%5];
   g.globalAlpha=(.3+rnd()*.69)*(y>294&&y<367?.38:1);
   if(i%14===0)flicker.push([x,y,r,shade,rnd()*T]);
   else circle(g,x,y,r,shade)
  }
 }
 c.drawImage(still,0,0);
 for(const [x,y,r,shade,p] of flicker){
  const k=.55+.42*sin(t*(.6+p*.26)+p);
  c.globalAlpha=k;
  if(r>.88)star(c,x,y,1.26,shade,true);
  else circle(c,x,y,r*1.52,shade)
 }
 c.globalAlpha=1
}

// 自动轮播采用不重复的洗牌轮次。计时和流星只在当前活动玩法中推进。
const runtime=new WeakMap(),rand=(a,b)=>a+(b-a)*Math.random();
function meteor(s,t,x,y,direction=-1,fire=false,angle=rand(.31,1.02)){
 const vx=direction*cos(angle),vy=sin(angle),len=rand(94,166)*(fire?1.4:1);
 s.rocks.push({x,y,vx,vy,len,t,dur:rand(1,1.5),fire});
 if(s.rocks.length>42)s.rocks.shift()
}
function rain(s,t,count,fire=false){
 const dir=Math.random()<.5?-1:1,angle=rand(.42,.91);
 for(let i=0;i<count;i++)meteor(s,t+i*rand(.072,.134),rand(38,442),rand(44,319),dir,fire,angle+rand(-.13,.13))
}
function trails(c,s,now,col){
 c.save();c.globalCompositeOperation='lighter';
 for(let i=s.rocks.length-1;i>=0;i--){
  const {x,y,vx,vy,len,t,dur,fire}=s.rocks[i],a=(now-t)/dur;
  if(a>=1){s.rocks.splice(i,1);continue}
  if(a<0)continue;
  const px=x+vx*740*(a-.46),py=y+vy*740*(a-.46);
  const tail=clamp(a*5)*len,tx=px-vx*tail,ty=py-vy*tail,ink=fire?'#ff9959':col;
  c.globalAlpha=min(1,sin(a*PI)*1.5);
  const beam=c.createLinearGradient(tx,ty,px,py);
  beam.addColorStop(0,ink+'00');beam.addColorStop(.75,ink+'8a');beam.addColorStop(1,'white');
  c.save();c.globalAlpha*=.21;
  line(c,tx,ty,px,py,beam,fire?11:5);c.restore();
  line(c,tx,ty,px,py,beam,fire?4:1.85);
  glint(c,px,py,fire?29:13,ink);circle(c,px,py,fire?2.8:1.4,'white');
  if(fire)for(let j=1;j<28;j++){
   const l=tail*(j/29),drift=sin(j*11+l*.16)*j*.4;
   c.globalAlpha=1-j/28;circle(c,px-vx*l+drift,py-vy*l-drift*.4,1.3,ink)
  }
 }
 c.restore()
}
function get(v){
 let s=runtime.get(v.state),o=v.state;
 if(!s){
  const i=v.items.includes(o.current)?o.current:v.items.includes(12)?12:v.items[0]??12;
  o.current=i;o.quiz=false;
  s={reveal:0,seq:v.items.join(),pool:[],rocks:[],next:v.t+12,shoot:v.t+1.42,traced:-10,start:-10};
  if(v.auto){meteor(s,v.t-.43,398,70,-1);meteor(s,v.t-.38,58,155,1)}
  runtime.set(o,s)
 }
 if(s.seq!==v.items.join()){
  s.seq=v.items.join();s.pool=[];
  if(!v.items.includes(o.current)&&v.items.length){o.current=v.items[0];s.next=v.t+12;o.quiz=false;s.reveal=0}
 }
 return s
}
function select(i,v){
 if(!maps[i])return;
 const s=get(v);
 v.state.current=i;v.state.quiz=false;s.reveal=0;s.next=v.t+12;
 s.traced=-10;s.start=v.t
}
function choose(v,s){
 if(!s.pool.length){
  s.pool=[...v.items];
  for(let n=s.pool.length-1;n>0;n--){
   let j=Math.floor(rand(0,n+1));[s.pool[n],s.pool[j]]=[s.pool[j],s.pool[n]]
  }
 }
 if(s.pool.length>1&&s.pool[0]===v.state.current)s.pool.push(s.pool.shift());
 const next=s.pool.shift();
 if(next===v.state.current&&v.items.length>1)return choose(v,s);
 return next??12
}
function action(i,v){
 const s=get(v),o=v.state,t=v.t,p=v.items,a=p.indexOf(o.current);
 if(i<3){
  if(!p.length)return;
  const id=i===2?choose(v,s):p[(a+(i===1?1:-1)+p.length)%p.length];select(id,v);
  return
 }
 if(i===3)rain(s,t,21);
 if(i===4)meteor(s,t,238,195,Math.random()<.5?1:-1,true);
 if(i===5){meteor(s,t,224,139,-1,false,.51);meteor(s,t+.16,285,220,-1,false,.51)}
 if(i===6)s.traced=t;
 if(i===7){
  if(o.quiz){o.quiz=false;s.reveal=t+8;s.next=t+12}
  else{select(choose(v,s),v);o.quiz=true}
 }
}
function hit(x,y,v){
 if(v.state.quiz)return action(7,v);
 const map=maps[v.state.current]||maps[12],dy=v.lower?-45:0;
 const hasText=v.extra||get(v).reveal>v.t,h=hasText?217+dy:285;
 const scale=min((hasText?360:400)/map.width,h/map.height);
 if(Math.abs(x-240)<=map.width*scale/2+20 &&
    Math.abs(y-(hasText?175+dy*.5:224))<=map.height*scale/2+20)return action(6,v);
 meteor(get(v),v.t,x,y,x>240?-1:1)
}
function beacon(c,x,y,r,ink,scale){
 // 细长的衍射芒只有几颗主星拥有，弱星仍有清楚的白色星核。
 glint(c,x,y,r*7.7,ink);
 c.save();c.translate(x,y);c.fillStyle='#f6fcff';
 for(let j=0;j<4;j++){
  const len=r*(j%2?4.25:3.1)*scale;
  c.beginPath();c.moveTo(0,len);
  c.quadraticCurveTo(.15*r,.8*r,1.2*r,.37*r);c.lineTo(-1.2*r,.37*r);
  c.quadraticCurveTo(-.15*r,.8*r,0,len);c.fill();
  c.rotate(PI/2)
 }
 c.restore();circle(c,x,y,r*1.06,ink);circle(c,x,y,r*.86,'#ffffff')
}
function constellation(c,id,x,y,w,h,col,t,progress=1,small=false){
 const {dots,edges,width,height,length,main}=maps[id];
 const k=min(w/width,h/height),pts=dots.map(([a,b,r])=>[x+k*(a-width/2),y+k*(b-height/2),r]);
 const manual=progress<1,phase=manual?progress:t===null||small?-1:((t*.19+id*.31)%1)*1.55;
 let tip;
 c.save();c.lineCap='round';c.lineJoin='round';
 c.beginPath();
 for(const [u,v,from,dist] of edges){
  if(!dist)continue;
  const [a,b]=pts[u],[d,e]=pts[v],f=(phase*length-from)/dist;
  const q=manual?clamp(f):1;
  if(q>0){c.moveTo(a,b);c.lineTo(a+(d-a)*q,b+(e-b)*q)}
  if(f>=0&&f<1)tip=[a+(d-a)*f,b+(e-b)*f]
 }
 // 先画一遍完整路径再统一描边，避免折点过亮。
 function stroke(ink,width){c.strokeStyle=ink;c.lineWidth=width;c.stroke()}
 if(!small){stroke(col+'10',12);stroke(col+'38',6.5)}
 stroke(col+(small?'da':'e9'),small?2.12:3.05);
 if(!small)stroke('#ffffff80',.96);
 pts.forEach(([a,b,r],i)=>{
  const pulse=t===null||small?0:sin(t*2.2+i*1.93);
  const size=small?1.45+.33*r:(1.85+.66*r)*(1+.058*pulse);
  if(!small&&main.includes(i))beacon(c,a,b,size,col,1+.18*pulse);
  else star(c,a,b,size,col,false,small?3.35:4.8)
 });
 if(tip){
  const [a,b]=tip;
  if(manual)beacon(c,a,b,5.3,'#ffdb91',1.15);
  else{glint(c,a,b,15,col);circle(c,a,b,1.9,'#fff')}
 }
 c.restore()
}
function icon(c,i){
 c.save();const color=tones[i%3];const n=maps[i];if(n)constellation(c,i,40,40,64,58,color,0,1,true);c.restore()
}
function draw(c,v){
 const o=v.state,s=get(v),t=v.t,col=tones[v.style]||tones[0];
 if(!v.auto){s.next=t+12;s.shoot=t+1.4}
 if(v.auto&&t>=s.shoot){
  const f=Math.random();
  if(f<.12)rain(s,t,6);else if(f<.36)action(5,v);else if(f<.46)action(4,v);else rain(s,t,1);
  s.shoot=t+rand(1.15,2.95)
 }
 const rotating=v.auto&&!o.quiz&&v.items.length>1;
 if(rotating&&t>=s.next)select(choose(v,s),v);
 c.save();field(c,t);trails(c,s,t,col);
 const alpha=clamp((t-s.start)*3.8+.32)*(rotating?clamp((s.next-t)*2.2):1),info=v.extra||o.quiz||s.reveal>t;
 c.globalAlpha=alpha;
 const id=o.current,card=cards[id],at=(t-s.traced)/2.5;
 const dy=v.lower?-45:0,y=info?175+dy*.5:224,h=info?217+dy:285;
 constellation(c,id,240,y,info?360:400,h,col,t,clamp(min(at,(t-s.start)*.95)));
 if(info){
  if(v.mirror){c.translate(480,0);c.scale(-1,1)}
  c.translate(0,dy);c.textAlign='center';c.textBaseline='middle';
  const title=o.quiz?'猜猜这是哪个星座':card.name,sub=o.quiz?'点击画面揭晓答案':card.tip;
  c.font='bold 26px "Microsoft YaHei",sans-serif';c.fillStyle='#f7fcff';
  c.fillText(title,240,321);
  const dx=c.measureText(title).width/2+20;
  for(const z of [-1,1]){
   const x=240+z*dx;star(c,x,321,1.7,col,true);line(c,x+z*10,321,x+z*54,321,col+'70',1)
  }
  if(!o.quiz){
   c.fillStyle=col;c.font='600 16px "Segoe UI",sans-serif';
   c.fillText(card.alias?card.en+'  ·  '+card.alias:card.en,240,349);
  }
  c.font='500 18px "Microsoft YaHei",sans-serif';c.fillStyle='#dce7f4';
  c.fillText(sub,240,o.quiz?357:379,428)
 }
 c.restore()
}
window.shoal.space={draw,action,hit,icon,names,cards,select};
})();
