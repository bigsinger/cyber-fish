// 五套节庆装饰由所有玩法共用。顶端和边角着色，中景保持透明，底部留给互动工具。
(() => {
'use strict';
const {sin,cos,PI}=Math,tau=PI*2,cache=[];
const themes=[
    ['#17496e','#66b7c8'],['#820719','#f02930'],['#003646','#0ea27c'],
    ['#191046','#4d49ac'],['#501859','#bf62cb'],['#a80310','#ff4427']
];
function path(g,c,d,w=0){
    const p=new Path2D(d);
    if(w){g.strokeStyle=c;g.lineWidth=w;g.stroke(p)}
    else{g.fillStyle=c;g.fill(p)}
}
function fill(g,c,x,y,w,h){g.fillStyle=c;g.fillRect(x,y,w,h)}
function oval(g,c,x,y,rx,ry=rx,angle=0){
    g.beginPath();g.ellipse(x,y,rx,ry,angle,0,tau);g.fillStyle=c;g.fill();
}
function grad(g,x,y,u,v,...colors){
    const f=g.createLinearGradient(x,y,u,v);
    colors.forEach((c,i)=>f.addColorStop(i/(colors.length-1),c));
    return f;
}
function halo(g,x,y,r,c){
    const f=g.createRadialGradient(x,y,0,x,y,r);
    f.addColorStop(0,c+'e0');f.addColorStop(.23,c+'7d');f.addColorStop(1,c+'00');
    fill(g,f,x-r,y-r,2*r,2*r);
}
function at(g,x,y,s,angle,fn){
    g.save();g.translate(x,y);g.rotate(angle);g.scale(s,s);fn(g);g.restore();
}
function sparkle(g,x,y,n,c,count=4,angle=0){
    g.beginPath();
    for(let i=0;i<count*2;i++){
        let a=angle+i*PI/count,r=i%2?n*(count===4?.22:.44):n;
        g.lineTo(x+r*sin(a),y-r*cos(a));
    }
    g.closePath();g.fillStyle=c;g.fill();
}
function blossom(g,x,y,r,c){
    for(let a=0;a<tau;a+=tau/5)
        oval(g,c,x+r*.56*cos(a),y+r*.56*sin(a),r*.58,r*.39,a);
    oval(g,'#ffe67f',x,y,r*.22);
}
function branch(g){
    path(g,'#4d1631','M-4 178Q14 133 28 120Q55 105 65 78 M18 130L7 88 M50 102L79 103',3.4);
    path(g,'#74213a','M42 113L53 78 M7 146L-2 119 M20 131L45 145 M56 90L93 69',2);
    for(const [x,y,r] of [[27,122,8],[45,144,6],[7,91,7],[12,103,10],[53,78,6],[61,89,8],[79,102,6],[92,69,4],[54,105,8],[10,144,6]])
        blossom(g,x,y,r,r%2?'#fff1b1':r%3?'#ff7b83':'#ffd3be');
}
function lantern(g){
    const gold=grad(g,-16,0,16,0,'#ef8634','#ffe999','#fff0a2','#ffaf28');
    fill(g,'#fec04d',-1,-100,2,96);
    fill(g,gold,-10,-4,20,8);
    fill(g,gold,-10,44,20,8);
    fill(g,'#ffa63b',-1,49,2,12);
    for(let j=-4;j<=4;j++)fill(g,j%2?'#ffd56a':'#ee6435',j,61,1,16+cos(j)*2);
    oval(g,'#ff952b',0,59,4);
    oval(g,grad(g,0,0,0,46,'#ad0328','#ff4324','#fd142a','#a6082b'),0,23,27,23);
    halo(g,0,24,30,'#ff9f36');
    for(let j=1;j<=3;j++){
        g.beginPath();g.ellipse(0,23,8.85*j,22.6,0,0,tau);
        g.strokeStyle='#ffdb7999';g.lineWidth=1.05;g.stroke();
    }
}
function spring(g){
    for(let i=0;i<3;i++){
        path(g,i===1?'#ca2436':'#ffcb57','M0 -8Q75 8 112 16T240 8T380 17T480 0',4-i);
    }
    for(let i=0;i<27;i++){
        const x=i*18.5,y=6+11*sin(x/82)**2;
        oval(g,'#ffe5a6',x,y,1.5);
    }
    branch(g);g.save();g.translate(480,24);g.scale(-.87,.87);branch(g);g.restore();
    for(const [x,y,s] of [[38,22,1.14],[93,12,.62],[391,16,.67],[444,40,1.08]]){
        halo(g,x,y+21*s,56*s,'#ff6334');at(g,x,y,s,0,lantern);
    }
}
function bauble(g,c,x,y,r){
    fill(g,'#ffe0a4',x-.6,0,1.2,y);
    fill(g,'#ffdc7e',x-r*.24,y-r-3,r*.48,6);
    oval(g,grad(g,x-r*.8,y-r,x+r*.6,y+r,'#fff7d1',c,c,'#400a3c'),x,y,r);
    oval(g,'#fff6c2aa',x-r*.4,y-r*.55,r*.29,r*.15,-.75);
    sparkle(g,x+1,y+1,r*.57,'#fff5cc',6);
}
function winter(g){
    for(let i=0;i<37;i++){
        const x=i*13.4,base=Math.abs(x-240)/240;
        at(g,x,6+24*base**5,.7+.7*base**2,sin(i*3)*.9,c=>{
            for(let n=0;n<22;n++){
                c.strokeStyle=['#042733','#0a5548','#0c7153','#2c9c78'][n%4];
                c.lineWidth=1.55;
                c.beginPath();c.moveTo(0,n-6);c.lineTo((n%2?1:-1)*(16-n*.67),5+n+4*sin(n));c.stroke();
            }
        });
    }
    path(g,'#00aa8794','M0 19Q100 48 240 22Q374 46 480 16',1.5);
    for(let i=0;i<29;i++){
        let x=i*17,y=23+10*Math.abs(sin(x/76));
        halo(g,x,y,9,'#ffc53e');oval(g,'#fffad5',x,y,1.65);
    }
    bauble(g,'#f52432',42,81,16);bauble(g,'#faae21',82,54,10);
    bauble(g,'#ffb423',446,91,15);bauble(g,'#e6152e',408,60,12);
    for(const x of [141,329]){
        fill(g,'#fdde92',x,15,.9,31);
        halo(g,x,50,15,'#ec9928');sparkle(g,x,50,10,'#ffdf89',5);
    }
}
function cloud(g){
    let d='M-8 44Q-17 35 -1 24Q21 -1 45 21C62 -20 102 -1 98 24Q118 9 139 27T180 33Q162 48 127 43Z';
    path(g,grad(g,0,3,0,46,'#bad6ff','#8a75ef','#4e3c8c06'),d);
    path(g,'#ffeaae',d,1.4);
    path(g,'#e6d9ff','M0 32Q32 4 51 33C79 49 103 20 83 13C54 6 60 35 76 26 M90 38Q110 17 132 32T165 37 M13 38Q31 18 38 36Q40 43 29 39',1.5);
}
function autumn(g){
    halo(g,396,72,97,'#ffb45e');halo(g,396,72,65,'#ffcb58');
    oval(g,grad(g,365,31,413,110,'#fffce9','#ffefb7','#ffa663'),396,72,41);
    // 月兔剪影
    const warm='#efad69';
    oval(g,warm,401,89,18,14,.39);oval(g,warm,390,76,10,10);
    oval(g,warm,392,62,3.8,13,.21);oval(g,warm,400,64,3.4,14,.68);
    oval(g,warm,420,90,5);oval(g,'#fff7c6',386,74,1.5);
    at(g,303,84,1,0,cloud);
    at(g,-15,34,.97,-.05,cloud);
    at(g,-29,84,.54,.04,cloud);
    path(g,'#593447','M483 14Q429 15 393 14T317 43 M481 16L444 54 M420 16Q394 8 363 0',3);
    for(let i=0;i<27;i++){
        let x=475-153*i/27,y=13+24*(i/27)**4+sin(i*2)*8;
        oval(g,'#4e907a',x,y,8,3,cos(i)*.75);
        blossom(g,x-5,y+4,3+2*sin(i)**2,i%2?'#ffe48c':'#fff5aa');
    }
}
const confetti=['#ffa928','#fe4c7f','#7dbaff','#ffe58b','#04d8be','#cc7efa'];
function balloon(g,x,y,r,c){
    at(g,x,y,r/20,x>200?.17:-.17,s=>{
        path(s,'#ffe6daaa','M0 24C13 38 -18 56 6 78',1.3);
        path(s,c,'M0 22L6 29H-5Z');
        const d='M0 24C-28 10 -27 -23 0 -23C27 -23 28 10 0 24';
        path(s,grad(s,-13,-17,13,15,'#fff4e2',c,c,'#883888'),d);
        path(s,'#fae0fd9c',d,1.1);oval(s,'#ffebf9b0',-11,-11,6,3,-.83);
    });
}
function birthday(g){
    path(g,'#fff0dc','M0 4Q130 40 240 6Q340 39 480 4',1.3);
    for(let i=0;i<20;i++){
        const x=13+i*24,y=6+16*(1-((i%10-4.5)/5)**2);
        at(g,x,y,1,.34*cos(i/3),u=>{
            const c=confetti[i%6];
            path(u,grad(u,-10,0,10,28,c,'#ffebfeb3'),'M-10 0H10L0 26Z');
            path(u,'#ffffffbb','M-8 4H8',1.8);
        });
    }
    balloon(g,11,48,19,'#ffcf51');balloon(g,59,58,16,'#ff5288');balloon(g,31,83,23,'#6cd8ff');
    balloon(g,477,55,19,'#45dfef');balloon(g,424,42,14,'#ffcd6e');balloon(g,446,80,25,'#fc537f');
}
function national(g){
    // 绸带、金星与和平鸽。
    const crimson=grad(g,0,0,480,82,'#e20021','#ff6130','#99000e','#ef3519','#940510');
    path(g,crimson,'M0 116Q6 124 50 75C158 4 360 -45 480 98L480 2V-5H0Z');
    path(g,'#ffddb4','M0 106C67 34 144 30 202 15Q375 -31 480 79',1.8);
    path(g,'#ffae57','M180 24Q373 -29 480 91',.85);
    path(g,grad(g,369,36,463,96,'#6e0a0e','#f92218','#ff7524'),'M350 9Q460 13 480 86V143Q456 54 350 9');
    path(g,'#ffe7a3','M378 22Q451 42 480 125',1.8);
    const gold=grad(g,18,20,63,64,'#ffb712','#fffdce','#ffbe45');
    sparkle(g,39,39,23,gold,5);
    [[70,12],[85,22],[88,38],[77,50]].forEach(([x,y],i)=>sparkle(g,x,y,6.8,'#ffe891',5,.36*i));
    for(const [x,y,s] of [[371,61,.84],[411,93,1.13],[450,134,.69]]){
        at(g,x,y,s,-.32,c=>{
            path(c,'#ffd8a1','M-15 1Q-11 -4 -5 -2L10 -11L4 0L14 9L1 5Z');
            path(c,'#fff9e5','M-19 0L-14 -2Q-11 -7 -5 -3Q-14 -21 -5 -17L3 -7Q10 4 19 4L13 6L17 10L7 7Q-6 6 -11 0Z');
        });
    }
}
function layer(f){
    const g=document.createElement('canvas').getContext('2d');
    g.canvas.width=480;g.canvas.height=224;
    const [c,d]=themes[f];
    fill(g,grad(g,0,0,0,114,c+'ea',d+'65',d+'00'),0,0,480,114);
    for(let x of [0,480]){g.save();g.globalAlpha=.7;halo(g,x,24,181,c);g.restore()}
    [null,spring,winter,autumn,birthday,national][f](g);
    return g.canvas;
}
function drawFestival(g,f,t=0){
    if(!f||!themes[f])return;
    g.save();
    g.drawImage(cache[f]||(cache[f]=layer(f)),0,0);
    for(let i=0;i<(f===2?68:34);i++){
        let a=i*13.54+t*.74,u=(i*.3657+t*(.043+.02*sin(i)))%1;
        let x=(i*293+16*sin(a)+480)%480,y=u*(f===2?424:255)-8;
        const side=Math.abs(x-240)/240;
        g.globalAlpha=Math.max(.15,side)*sin(PI*u)*(.85+.15*cos(a));
        if(f===1){
            oval(g,i%2?'#ffd991':'#ff9b9e',x,y,3.4,1.5,a);
        }else if(f===2){
            if(i%8===0)sparkle(g,x,y,5,'#ffffff',6,a);
            else oval(g,'#e7fff9',x,y,1.45+sin(a)*.75);
        }else if(f===3){
            if(i%3===0)blossom(g,x,y,3,'#ffe996');
            else sparkle(g,x,y,4.1,'#fff2cc');
        }else if(f===4){
            at(g,x,y,1,a,m=>fill(m,confetti[i%6],0,0,3*cos(a),6));
        }else sparkle(g,x,y,1.9+sin(a),i%2?'#fff881':'#fff9c8',5,a);
    }
    for(let i=0;i<8;i++){
        const x=i*61+18,y=20+21*sin(i*1.4)**2;
        g.globalAlpha=.5+.5*sin(1.6*t+3.4*i);
        sparkle(g,x,y,5,'#fff8ce');halo(g,x,y,7,'#fff2a5');
    }
    g.restore();
}
function festThumb(g,f){
    g.save();g.scale(.25,.25);
    const [a,b]=themes[f];
    fill(g,grad(g,0,0,0,288,a,b),0,0,480,288);
    if(!f){halo(g,321,93,84,'#ffdfa3');oval(g,'#fff2d6',321,93,27)}
    for(let j=0;j<3;j++){
        g.beginPath();g.moveTo(0,287);
        for(let i=0;i<=480;i+=3)
            g.lineTo(i,185+j*33+32*cos(i/53-j*7)+19*cos(i/26+j*.4)+5*sin(i/6+j*1.2));
        g.lineTo(480,288);g.lineTo(0,288);g.closePath();
        g.fillStyle=['#0e173b38','#09173a4a','#040f2d68'][j];g.fill();
    }
    if(f){
        // 缩略图压低地平线，聚焦角落的节庆图案。
        g.save();
        const right=f===3;
        if(right)g.translate(-480,0);
        const z=f===2||f===4?1.7:2;g.scale(z,z);drawFestival(g,f,2);g.restore();
    }
    g.restore();
}
window.drawFestival=drawFestival;window.festThumb=festThumb;
})();
