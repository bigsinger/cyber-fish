// 赛博烟花 · 浏览器端原型。夜景分层缓存，焰火由发射时刻、速度、阻力及重力决定。
(() => {
'use strict';
const PI = Math.PI, TAU=PI*2, {sin,cos,pow,max,min,exp}=Math;
const backgrounds=[],halos=new Map(),shows=new WeakMap(),waterline=353;

function rng(seed){
    let n=seed|0;
    return ()=>((n=Math.imul(n,1664525)+1013904223|0)>>>0)/4294967296;
}
function surface(size=480){
    const canvas=document.createElement('canvas');
    canvas.width=canvas.height=size;
    return canvas.getContext('2d');
}
function grad(g,y0,y1,...colors){
    const a=g.createLinearGradient(0,y0,0,y1);
    colors.forEach((c,i)=>a.addColorStop(i/(colors.length-1),c));
    return a;
}
function rect(g,c,x,y,w,h){g.fillStyle=c;g.fillRect(x,y,w,h)}
function disk(g,c,x,y,r){
    g.beginPath();g.arc(x,y,r,0,TAU);g.fillStyle=c;g.fill();
}
function poly(g,c,...points){
    g.beginPath();for(let i=0;i<points.length;i+=2)g.lineTo(points[i],points[i+1]);
    g.closePath();g.fillStyle=c;g.fill();
}
function line(g,c,w,...points){
    g.beginPath();for(let i=0;i<points.length;i+=2)g.lineTo(points[i],points[i+1]);
    g.strokeStyle=c;g.lineWidth=w;g.stroke();
}
function glow(g,c,x,y,r){
    let texture=halos.get(c);
    if(!texture){
        let a=surface(64),fill=a.createRadialGradient(32,32,0,32,32,32);
        for(const [v,h] of [[0,'ff'],[.08,'bb'],[.22,'64'],[.5,'22'],[1,'00']])fill.addColorStop(v,c+h);
        rect(a,fill,0,0,64,64);texture=a.canvas;halos.set(c,texture);
    }
    g.drawImage(texture,x-r,y-r,r*2,r*2);
}
function bulb(g,c,x,y,r=4){
    glow(g,c,x,y,r);disk(g,'#fff5d9',x,y,.8);
}
function star(g,x,y,s,c){
    poly(g,c,x,y-s,x+.12*s,y-.12*s,x+.75*s,y,x+.12*s,y+.12*s,x,y+s,x-.12*s,y+.12*s,x-.75*s,y,x-.12*s,y-.12*s);
}
function city(g,r){
    for(let depth=0;depth<3;depth++){
        for(let x=-10; x<480;){
            let w=7+r()*(11+8*depth), h=10+r()*[47,60,31][depth];
            let y=waterline-h-6;
            const c=['#414887','#1c275a','#0c143a'][depth],neon=['#fd68cc','#59edff','#ffb95a','#aca0ff'][Math.floor(4*r())];
            rect(g,c,x,y,w,h+6);rect(g,'#0e133e83',x,y,w*.26,h+6);
            if(r()>.4)rect(g,c,x+3,y-4,w-7,4);
            if(depth && r()>.25){
                rect(g,neon,x,y,w,.9);rect(g,neon+'83',x+w*.26,y,1,h);
                if(r()>.5)for(let j=0;j<4;j++)rect(g,neon+'92',x+2,y+2.4*j+1,w-4,1);
            }
            if(depth)for(let j=0;j<h-4;j+=4)for(let i=2;i<w-1;i+=3){
                if(r()>.5)rect(g,r()>.62?'#ffddb6':neon+'9a',x+i,y+j+3,1.6,1.3);
            }
            x+=w+1;
        }
        if(depth===1){
            // 玻璃楼与观景塔
            for(let i=0;i<3;i++){
                let x=[38,175,407][i],y=[251,236,252][i],c=['#65ebff','#7faaff','#fa85f9'][i];
                poly(g,'#0b1540',x-12,350,x-8,y,x+10,y+12,x+16,350);
                for(let j=0;j<21;j++)rect(g,j%4===0?c:c+'70',x-6,y+13+j*4,15+j*.2,1);
                line(g,c,1.6,x-11,346,x-8,y,x+10,y+12,x+15,346);
                line(g,'#b6faff',.7,x-6,346,x-5,y+5);
                bulb(g,c,x-8,y);
            }
            g.save();g.translate(112,0);
            line(g,'#0b1232',5,0,222,0,350);line(g,'#fcb9f7',1,0,199,0,345);
            line(g,'#9f83ff',2,-13,343,-3,261,0,217,3,261,13,343);
            for(let j=0;j<11;j++)line(g,'#ff9cce',.75,-4-j*.55,271+6*j,4+j*.55,277+6*j);
            for(let j=0;j<3;j++){
                const y=[257,229,300][j],n=[11,5,14][j];
                disk(g,'#161644',0,y,n);
                for(let k=-.7;k<.8;k+=.38){
                    const dx=n*Math.sqrt(1-k*k);
                    line(g,k<0?'#f763ca':'#94cbff',1.5,-dx,y+n*k,dx,y+n*k);
                }
                glow(g,'#fa50ee',0,y,22);
            }
            bulb(g,'#ff3458',0,199,6);g.restore();
        }
    }
    // 江上吊桥
    for(const x of [263,369]){
        poly(g,'#15163c',x-5,354,x-2,282,x+2,282,x+5,354);
        line(g,'#f38afb',1.4,x-4,348,x-2,282,x+2,282,x+4,348);
        bulb(g,'#fb667a',x,282,6);
        for(let i=0;i<=9;i++){
            let dx=5*i+3,y=287+10*i*.41;
            for(let d of [-1,1])line(g,'#c3dfffab',.8,x+2*d,y,x+dx*d,329);
        }
    }
    rect(g,'#101539',208,329,225,6);rect(g,'#68e2ff',208,329,225,1);
    for(let i=0;i<47;i++)bulb(g,'#ff9257',205+5*i,328,3);
}
function lake(g,r){
    for(let row=0;row<2;row++){
        const base=row?329:300;
        for(let x=-50;x<530;x+=63+r()*60){
            let y=base-30-r()*(row?49:92),w=90+r()*90,d=base-y;
            const crags=[x-w,base+10];for(let k=-20;k<=20;k++){
                crags.push(x+w*k/20,y+d*Math.abs(k)/20+(k?r()*7:0));
            }
            poly(g,row?'#1c3262':'#34508a',...crags,x+w,base+10);
            poly(g,row?'#101e40':'#233669',x,y,x+21,y+d*.5,x+9,y+d*.45,x+w*.43,base+7,x+w,base+7);
            let snow=[x,y,x+w*.32,y+d*.38];
            for(let i=10;i>=-10;i--)snow.push(x+w*i*.032,y+d*(Math.abs(i)*.023+.09+r()*.14));
            poly(g,row?'#6384ae':'#8fadd2',...snow);
            poly(g,'#cedcf7',x,y,x-8,y+d*.18,x-6,y+d*.12,x-w*.31,y+d*.33);
        }
        rect(g,'#16305c',0,base,480,354-base);
    }
    for(let j=0;j<2;j++)for(let x=0;x<480;x+=1+r()*4){
        let h=8+r()*(17+21*j)*(1-.7*sin(x/150)),y=337+16*j;
        rect(g,'#0c1e39',x,y-h,1,h);
        for(let k=1;k<=3;k++)poly(g,j?'#08162b':'#162d50',x,y-h+(.25*k-.25)*h,x-.075*h*k,y-h+.33*h*k,x+.075*h*k,y-h+.33*h*k);
    }
    for(let x=241;x<334;x+=26){
        let y=332+r()*6;rect(g,'#261f37',x,y,22,353-y);
        poly(g,'#90b1d3',x-3,y,x+10,y-8,x+24,y);rect(g,'#daebfc',x-3,y,27,2);
        for(let j=0;j<3;j++){rect(g,'#ffe1a7',x+2+j*7,y+4,3,4);glow(g,'#ffa75d',x+4+j*7,y+5,9)}
    }
}
function coast(g,r){
    for(let j=0;j<3;j++){
        let coast=[0,354];
        for(let x=0;x<500;x+=6)coast.push(x,318+12*j+10*sin(x/55+j)+r()*5);
        poly(g,['#52487b','#2b3162','#0f1d43'][j],...coast,500,354);
    }
    for(let i=0;i<55;i++)bulb(g,'#ffa75b',r()*230,338+r()*12,3);
    poly(g,'#0a112c',252,357,297,318,342,301,369,301,403,311,432,338,480,320,480,358);
    for(let i=0;i<24;i++){
        let x=270+r()*210,y=352-r()*13;
        poly(g,'#172947',x,y+5,x+10,y-8,x+19,y-10,x+15,y+3);
    }
    poly(g,'#c7bbd6',328,307,335,234,355,234,363,307);
    poly(g,'#e4566a',330,281,331,265,358,265,360,281);
    poly(g,'#363859b0',345,234,355,234,363,307,345,307);
    rect(g,'#112043',326,232,38,6);rect(g,'#ffea99',335,214,20,17);
    for(let i=333;i<358;i+=8)rect(g,'#1b254d',i,212,2,19);
    poly(g,'#17213e',327,215,345,200,364,215);
    rect(g,'#142040',342,291,6,16);rect(g,'#ffeba1',342,246,6,8);
    line(g,'#122144',1,345,200,345,191);bulb(g,'#f85376',345,191);
}
function landscape(bg){
    const sky=surface(),shore=surface(),sea=surface(),r=rng(17+bg),stars=[];
    const colors=[
        ['#030727','#14174a','#403775','#df6393'],
        ['#030e21','#0c294c','#156887','#74eddb'],
        ['#0d082e','#252151','#71316b','#ff8d6d']
    ][bg];
    rect(sky,grad(sky,0,waterline,...colors),0,0,480,waterline+1);
    sky.globalCompositeOperation='lighter';
    for(let i=0;i<105;i++){
        let x=r()*480,y=waterline-18-r()*92;
        sky.globalAlpha=r()*.18;sky.save();sky.translate(x,y);sky.scale(2,.35);
        glow(sky,colors[3],0,0,36+r()*55);sky.restore();
    }
    for(let i=0;i<510;i++){
        let x=r()*480,y=r()*300;
        sky.globalAlpha=.2+r()*.8;
        if(i%17===0)stars.push([x,y,r()]);
        disk(sky,'#f7eeff',x,y,.25+r()*.56);
    }
    let mx=[411,403,403][bg],my=[63,77,57][bg],mr=[14,27,19][bg];
    sky.globalAlpha=.54;glow(sky,'#98cfff',mx,my,90);glow(sky,'#fff6c8',mx,my,mr*2);
    sky.globalCompositeOperation='source-over';sky.globalAlpha=1;
    disk(sky,'#fef6dc',mx,my,mr);
    if(bg!==1)disk(sky,'#232554',mx+mr*.37,my-mr*.3,mr*.94);
    else for(let i=0;i<20;i++){
        let a=r()*TAU,d=r()*.82*mr;
        disk(sky,'#afa3ae29',mx+cos(a)*d,my+sin(a)*d,r()*4);
    }
    [city,lake,coast][bg](shore,r);
    rect(shore,'#030c22',0,351,480,2);
    if(bg!==1)for(let i=0;i<58;i++){
        let x=r()*480;
        if(bg===2&&x>235)continue;
        bulb(shore,i%4?'#ffb463':'#81ddff',x,350,r()*5+1);
    }
    rect(sea,grad(sea,waterline,480,colors[1],'#071029','#030b1f'),0,waterline,480,480-waterline);
    for(let i=0;i<1100;i++){
        let y=r()*128;
        rect(sea,r()>.45?'#01071d50':colors[2]+'60',480*r(),waterline+1+y,r()*(8+y*.12),.25+r());
    }
    return {sky:sky.canvas,shore:shore.canvas,sea:sea.canvas,stars,mx};
}

function display(g,t,bg){
    for(let [x,y,n] of bg.stars){
        g.globalAlpha=.46+.45*sin(t*(1.7+n)+x);
        star(g,x,y,n*3.6+1,'#fffdf1');glow(g,'#91c9ff',x,y,5);
    }
    g.globalAlpha=1;
}
function beacon(g,t){
    g.save();g.globalCompositeOperation='lighter';
    const y=127+54*sin(t*.48);
    const beam=g.createLinearGradient(0,0,345,0);
    beam.addColorStop(0,'#ffe3bc00');beam.addColorStop(.8,'#ffd9ac31');beam.addColorStop(1,'#ffe6b8b0');
    poly(g,beam,345,222,0,y-38,0,y+44);
    glow(g,'#fffacb',345,222,48);g.restore();
}
function ripples(g,t,source,moonX){
    g.save();g.globalCompositeOperation='lighter';
    // 水面透视压缩天空，近处的波纹位移较大。
    for(let y=0;y<127;y++){
        const dy=y+waterline,n=y*.0078,x=sin(y*.81+t*2.2)+sin(y*3.8-t*1.5)*1.2+cos(y*.39+t*.8);
        const sx=x*(1.3+n*4.9);
        g.globalAlpha=.52-.26*n+.08*sin(.6*y+t*4);
        g.drawImage(source,0,Math.floor(350-y*2.62+x*2),480,3,-24+sx,dy,528,1);
    }
    for(let i=0;i<85;i++){
        const f=i/85,y=waterline+124*f;
        g.globalAlpha=.13+.09*sin(4.5*t+i*.84);
        rect(g,'#c9d8ff',moonX+(14+f*25)*sin(i*i*1.5+t*.2),y,1+f*17,.9);
    }
    g.restore();
}
function boat(g,t,d){
    const x=d===0?(t*6+173)%586-52:515-(t*4+102)%585;
    g.save();g.translate(x,391+2*sin(t*1.2+d)+d*32);g.scale(d?-.66:.83,d?.66:.83);
    for(let j=0;j<11;j++){
        const len=28+20*sin(t+j);
        rect(g,'#79e8ff40',-26-j*3-len,j*.73,len,1);
        rect(g,'#e89d5740',12*sin(3.2*j+t),j*1.47,8,1);
    }
    g.rotate(sin(t*1.7)*.028);
    poly(g,'#050b1c',-26,-7,16,-7,32,-11,22,0,-22,0);
    rect(g,'#12142f',-15,-15,27,10);
    rect(g,'#050b1c',-19,-17,34,3);
    for(let j=0;j<6;j++)rect(g,'#ffca83',-13+j*4,-13,3,5);
    rect(g,'#081229',2,-29,1.3,12);bulb(g,'#ff504d',2,-29);
    glow(g,'#ffaa56',1,-10,10);g.restore();
}

// 每种烟花由一组极坐标曲线塑形。style 指定明暗与色盘，不改变烟花轮廓。
const palettes=[
    ['#ffa632','#ffdf8f','#ff6024','#ffe6b6','#ff8c4a','#ffc965'],
    ['#ffb451','#fe397a','#2adaff','#ff3894','#64ffd1','#a571ff'],
    ['#55cbff','#7e98ff','#a2fff6','#c690ff','#b6f4ff','#5ca6ff']
];
const secondary=['#fff4be','#ffbf67','#c69dff','#ffb9bd','#aecbff','#ff52dd'];
function shell(kind,when,x,y,size,style,seed,fest=0){
    const random=rng(seed),key=kind%6,a=palettes[style][key],b=style===1?secondary[key]:palettes[style][(key+3)%6];
    const body={when,x,y,size,kind,skin:a,groups:[],origin:x*.47+122+55*(random()-.5)};
    if(fest===1 || fest===5)body.skin=kind%2?'#ff4036':'#ffb233';
    if(fest===2)body.skin=kind%2?'#ff4964':'#50ffa6';
    if(kind>=9){body.seed=seed;return body}
    if(kind===6){body.skin='#b7deff';return body}
    if(kind===7){
        body.children=[{delay:0,s:shell(1,0,x,y,size*.5,style,seed+1,fest)}];
        for(let j=0;j<5;j++){
            const a=seed*.17+TAU*j/5;
            const child=shell(1,0,x+.61*size*cos(a),y+.61*size*sin(a),size*.4,style,seed+2+j,fest);
            child.skin=palettes[style][(j+2)%6];
            child.groups.length=1;
            child.groups[0].color=child.skin;
            body.children.push({delay:.41+.063*j,s:child});
        }
        return body;
    }
    if(kind===8)body.skin='#ffb937';
    const tilt=(random()-.5)*.56;
    for(let layer=0;layer<3;layer++){
        let n=[[68,34,28],[45,45,30],[58,37,12],[56,31,14],[19,16,15],[74,33,16],null,null,[54,25,16]][kind][layer];
        const points=[],color=layer===0?body.skin:layer===1?(kind===8?'#fff297':b):'#ffecaa';
        const u=layer===0?1:layer===1?.76:.34;
        for(let i=0;i<n;i++){
            let angle=TAU*i/n+random()*.025;
            let length=u*(.88+.16*random());
            let dx=cos(angle)*length,dy=sin(angle)*length;
            let life=1.33+.48*random(),pull=16;
            if(kind===8){
                dx=cos(angle)*u*(.84+.27*random());
                dy=sin(angle)*u*(.52+.35*random())-.28;
                life=2.32+.33*random();pull=46;
            }else if(kind===0){
                life+=.82;pull=21;
                length=u*(.76+.3*random());
                dx=cos(angle)*length;dy=sin(angle)*length*.86-.08;
            }else if(kind===1){
                length*=.9+.16*cos(9*angle+layer*.35);
                dx=cos(angle)*length;dy=sin(angle)*length;
            }else if(kind===2 && layer<2){
                const c=cos(tilt),s=sin(tilt);
                length=u*(.97+.04*random());
                dx=(cos(angle)*c-.65*sin(angle)*s)*length;
                dy=(cos(angle)*s+.65*sin(angle)*c)*length;
                pull=9;
            }else if(kind===3 && layer<2){
                dx=u*pow(sin(angle),3);
                dy=-u*(13*cos(angle)-5*cos(2*angle)-2*cos(3*angle)-cos(4*angle)+2)/17;
                pull=9;
            }else if(kind===4){
                const p=(i/(n-1)-.5)*2;
                length=(.83+random()*.27)*(1-.18*layer);
                dx=p*length;dy=(-1.07+p*p*.47)*length+.34;
                pull=26;life+=.4;
            }else if(kind===5 && layer<2){
                let p=angle-PI/2;
                length=u*(.28+.8*Math.abs(sin(2*p))+.12*cos(12*p));
                dx=cos(p)*length*1.15;dy=sin(p)*length*(sin(p)<0?1:.8);
                pull=9;
            }
            points.push({dx:dx*size,dy:dy*size,life,pull:pull*(1+.18*random()),phase:random()*TAU});
        }
        body.groups.push({points,color});
    }
    return body;
}
// 白底采用高饱和度的彩色火星。改变底色时只换色盘，保留在途烟花的轨迹。
const inks=new Map();
function onPaper(hex){
    if(!inks.has(hex)){
        const rgb=[1,3,5].map(i=>parseInt(hex.slice(i,i+2),16));
        const lo=min(...rgb),span=max(1,max(...rgb)-lo);
        const ink=rgb.map(c=>Math.round(23+179*(c-lo)/span).toString(16));
        inks.set(hex,'#'+ink.join(''));
    }
    return inks.get(hex);
}
function silverTree(g,f,age,white,skin){
    const r=f.size,core=white?skin:'#fffffc',amber=white?'#ce3616':'#ffd888';
    for(let i=0;i<9;i++){
        const level=i>>1,side=i===8?0:i%2?1:-1,u=age-.075*level;
        const a=min(1,max(0,(2.18-u)*1.25));
        if(!a||u<=0)continue;
        const base=f.y-r*.15*level,dx=r*side*(.82-.12*level),dy=r*(side?.42:.5);
        let x=f.x,y=base;
        g.globalAlpha=a*.7;
        if(i%2===0&&i)line(g,skin,2,x,y,x,base+r*.15);
        for(let j=1;j<=8;j++){
            const p=min(1,u*2.4)*j/8,X=f.x+dx*p,Y=base-dy*p*(2-p);
            line(g,skin,1.3,x,y,X,Y);
            glow(g,j%3?skin:amber,X,Y,7);
            if((Math.floor(age*24)+j+i)%7===0)star(g,X,Y,4,core);
            x=X;y=Y;
        }
        for(let k=0;k<9;k++){
            const q=u-.4-(k%3)*.08;
            if(q<=0||q>=1.57)continue;
            const vx=r*.084*(k-4),vy=r*(.23+.08*((k*7+i)%5)),color=k%3?skin:amber;
            const at=t=>{const p=1-(1-min(1,t))**2;return [x+vx*p,y-vy*p+r*.84*t*t]};
            const [X,Y]=at(q);
            g.globalAlpha=a*min(1,1.57-q)*(.78+.22*cos(33*q+i+k));
            line(g,color,1,...at(max(0,q-.075)),X,Y);glow(g,color,X,Y,8);
            if((k+i+Math.floor(age*24))%4===0)star(g,X,Y,4,core);
            else disk(g,core,X,Y,1);
        }
    }
    g.globalAlpha=1;
}
function launch(g,f,start,solid,white,skin){
    const base=solid?465:waterline-13,flame=white?'#de4322':'#ffac38';
    if(start<.46){
        g.globalAlpha=min(1,(.46-start)*4);
        glow(g,flame,f.origin,base,25);
        for(let j=0;j<12;j++){
            const q=(start*4+j*.37)%1;
            disk(g,flame,f.origin+2*(j*7%15-7)*q,base-2*(6+j%5)*q*(1.6-q),1.8-q);
        }
        star(g,f.origin,base,7,white?skin:'#fffcea');
        g.globalAlpha=1;
    }
    if(start<.22)return;
    start-=.22;
    const u=min(1,max(0,start/.72));
    const path=t=>{
        const y0=base,x=f.origin+(f.x-f.origin)*t,y=y0+(f.y-y0)*(1.7*t-.7*t*t);
        return [x,y];
    };
    let [x,y]=path(u);
    for(let j=0;j<24&&j*.009<u;j++){
        const [sx,sy]=path(u-j*.009);
        g.globalAlpha=1-j/24;
        rect(g,skin,sx+sin(j*2+u*5)*j*.14,sy,1.6,1.7);
        if(j%4===0)glow(g,skin,sx,sy,5);
    }
    g.globalAlpha=1;glow(g,skin,x,y,13);disk(g,white?skin:'#ffffec',x,y,1.6);
}
// 烟花共用同一套粒子轨迹。种子只在点火时展开一次，先后爆开的花蕊也随弹体移动。
const burstPalette=['#ff3f65','#ff8524','#ffd058','#aeff42','#2bffae','#33caff','#8d66ff','#ff43c0','#ffe4a1','#87fff5','#ffa6e4'];
const dayPalette=['#cf1343','#d3460c','#b47103','#428909','#008968','#0061c9','#5f2ac8','#ae0ca0','#ac5c07','#007f91','#d72776'];
function blossom(f){
    const random=rng(f.seed),turn=random()*TAU,sparks=[],flashes=[];
    const jitter=n=>(random()-.5)*n;
    function emit(dx,dy,hue,delay,extra){
        sparks.push({dx,dy,hue,delay,x:0,y:0,pull:16+random()*8,life:1.48+random()*.63,
            speed:2.92+random()*.58,tail:.34+random()*.19,power:.61+random()*.39,
            seed:random()*TAU,head:5+random()*3,...extra});
    }
    function bud(x,y,time,n,r,hue){
        flashes.push({x,y,time,hue,r});
        for(let i=0;i<n;i++){
            const a=i*TAU/n+jitter(.13),d=r*(.25+random()*.85);
            emit(cos(a)*d,sin(a)*d,i%3?hue:8,time+random()*.06,
                {x,y,tail:.26,speed:4.3,pull:14+random()*16,life:.67+random()*.68,head:4+random()*3});
        }
    }
    if(f.kind===9){
        // 十字裂星：每簇母星有独立的引信，偏转后分裂，末端再散成碎金。
        for(let i=0;i<7;i++){
            const a=turn+TAU*i/7+jitter(.1),d=i%2?58:76,hue=[0,5,7,4,6,1,9][i];
            const split=.39+random()*.31,dx=d*cos(a),dy=d*sin(a)-8;
            const x=dx*(1-exp(-4*split)),y=dy*(1-exp(-4*split))+14*split*split;
            for(let j=0;j<6;j++)emit(dx+jitter(7),dy+jitter(7),j%2?hue:8,0,
                {pull:14,speed:4,life:split+.18,tail:.23,head:9});
            bud(x,y,split,11,15,hue);
            const tilt=jitter(.85);
            for(let b=0;b<4;b++){
                const angle=tilt+b*PI/2,len=29+random()*17;
                for(let j=0;j<6;j++){
                    const z=angle+jitter(.19),r=len*(.7+.35*random());
                    emit(r*cos(z),r*sin(z),j<3?2:j<5?hue:8,split+j*.012,
                        {x,y,tail:.45,speed:3.15,pull:11+random()*14,life:1.15+random()*.55});
                }
            }
        }
        bud(0,0,.68,22,23,2);
    }else if(f.kind===10){
        // 三层大丽花，外圈先开。长轨迹与同色的短星交替，避免整齐的同心圆。
        for(let j=0;j<3;j++){
            const n=[98,71,46][j];
            for(let i=0;i<n;i++){
                const a=TAU*i/n+jitter(.032),r=[120,90,62][j]*(.86+.17*random());
                const hue=(Math.floor((a+turn)*8/TAU)+j*2)&7;
                emit(cos(a)*r,sin(a)*r-8,hue,.15*j+random()*.07,
                    {tail:.47+random()*.21,speed:2.45+random()*.58,pull:15+random()*9,life:1.67+random()*.52});
            }
        }
        bud(0,0,.44,54,39,2);
    }else if(f.kind===11){
        // 三股彗尾沿不同角速度卷出，臂间的细星比亮芯漂得更远。
        for(let j=0;j<3;j++)for(let i=0;i<79;i++){
            const z=i/79,a=turn+TAU*j/3+jitter(i%3?.11:.31);
            emit(a,(.095+z)*105+jitter(i%3?5:18),[5,6,9,5,6,7][(j+Math.floor(z*5))%6],
                .33*z+random()*.07,{orbital:1,pull:6+random()*7,life:1.67+random()*.53,
                    tail:.19+random()*.15,head:i%5===0?10:4.6,power:i%3?.85:.42});
        }
        bud(0,0,.22,24,22,9);
    }else if(f.kind===12){
        // 双环在不同平面展开，亮星带着同轨的细小伴星划过花心。
        for(let j=0;j<2;j++)for(let i=0;i<103;i++){
            const a=turn+i*TAU/103+jitter(.02),r=111+jitter(i%3?6:16);
            emit(a,r,j?(i%5?7:10):(i%5?5:9),j*.15+random()*.1,
                {orbital:2,tilt:j?1:-1,pull:7+random()*3,head:i%7?5:10,life:1.8+random()*.51,
                    power:i%3?.84:.49,tail:.11+random()*.14});
        }
        bud(0,5,.37,64,42,2);bud(0,11,1.04,36,31,8);
    }else if(f.kind===13){
        // 金棕榈：主枝挑起，细丝受重力弯折，碎金沿枝条继续下坠。
        for(let j=-7;j<=7;j++){
            const side=j/7,dx=side*117,dy=-68-61*(1-side*side)+jitter(25),delay=Math.abs(side)*.13;
            for(let i=0;i<15;i++){
                const z=.8+random()*.29;
                emit(dx*z+jitter(10),dy*z+jitter(16),i%4===0?8:i%3===0?1:2,delay+random()*.08,
                    {tail:.66+random()*.3,speed:1.73+random()*.55,pull:32+random()*39,
                     power:i%3?.58:.88,life:1.86+random()*.54,head:i%4?4.6:8});
            }
        }
        for(let i=0;i<31;i++)emit(jitter(16),-random()*46,8,random()*.19,
            {life:1.1+random()*.71,pull:66+random()*35,tail:.48,head:4});
    }else{
        // 翡翠色瀑布先炸开为宽冠，流萤在落星之间较慢地飘移。
        for(let i=0;i<191;i++){
            const z=random()*2-1,r=1-z*z;
            emit(z*121,-36-69*r+jitter(48),[4,4,9,5,3,5][i%6],random()*.31,
                {speed:2.8+random(),tail:.25+random()*.29,pull:38+random()*49,life:1.8+random()*.52});
        }
        for(let i=0;i<60;i++){
            const a=random()*TAU;
            emit(cos(a)*(40+random()*69),sin(a)*42-40,i%2?8:2,.21+random()*.78,
                {pull:17+random()*39,life:1.24+random()*.53,tail:.065,head:7+random()*5,drift:true});
        }
        bud(0,-13,.36,26,37,4);
    }
    return {sparks,flashes};
}

// 轨迹坐标复用，避免在每次绘制几百颗粒子时分配数组。
const orbit=new Float32Array(10);
function sample(p,t,i){
    const d=1-exp(-p.speed*t);
    let x,y;
    if(p.orbital===1){
        const a=p.dx+1.86*t-.045*p.dy*d,r=p.dy*d;
        x=cos(a)*r;y=sin(a)*r*.87;
    }else if(p.orbital===2){
        const a=p.dx+1.22*p.tilt*t,r=p.dy*d,c=cos(a),s=sin(a);
        x=(c-.22*p.tilt*s)*r;y=(.4*s+.6*p.tilt*c)*r;
    }else{
        x=p.x+p.dx*d;y=p.y+p.dy*d;
        if(p.drift)x+=7*sin(p.seed+t*4);
    }
    orbit[i]=x;orbit[i+1]=y+p.pull*t*t;
}
function artFire(g,f,age,white){
    const {sparks,flashes}=f.bloom||(f.bloom=blossom(f));
    const colors=white?dayPalette:burstPalette,scale=f.size/108;
    g.save();g.translate(f.x,f.y);g.scale(scale,scale);g.lineCap='round';g.lineJoin='round';
    if(age<.4){
        g.globalAlpha=.75*(1-age/.4);glow(g,white?colors[1]:'#ffcf79',0,0,77);
        star(g,0,0,19*(1-age/.4),white?colors[0]:'#fff6cd');
    }
    for(const b of flashes){
        const t=age-b.time;
        if(t<0||t>.35)continue;
        g.globalAlpha=.78*(1-t/.35);glow(g,colors[b.hue],b.x,b.y,b.r*1.5);
        star(g,b.x,b.y,10*(1-t/.35),white?colors[b.hue]:'#fff9bc');
    }
    for(const p of sparks){
        const t=age-p.delay;
        if(t<0||t>p.life)continue;
        const color=colors[p.hue],sparkle=.74+.26*sin(p.seed+t*(p.drift?9:23));
        const fade=min(1,(p.life-t)*2.7)*p.power;
        const dt=min(t,p.tail)*.25;
        for(let j=0;j<=4;j++)sample(p,t-j*dt,2*j);
        const x=orbit[0],y=orbit[1],ink=white?color:'#fffad9';
        // 将长光轨拆成余辉与高温段，各段由真实的历史位置连成。
        g.strokeStyle=color;
        g.globalAlpha=.22*fade;
        g.lineWidth=white?1.15:1.58;
        g.beginPath();g.moveTo(orbit[8],orbit[9]);
        g.quadraticCurveTo(orbit[6],orbit[7],orbit[4],orbit[5]);
        g.quadraticCurveTo(orbit[2],orbit[3],x,y);
        g.stroke();
        g.globalAlpha=.56*fade;
        g.lineWidth=1.08;
        g.beginPath();g.moveTo(orbit[4],orbit[5]);g.quadraticCurveTo(orbit[2],orbit[3],x,y);g.stroke();
        g.globalAlpha=fade*sparkle;
        glow(g,color,x,y,p.head*1.43);
        g.fillStyle=ink;
        g.fillRect(x-.88,y-.88,1.76,1.76);
        if(p.head>7.4&&sparkle>.8)star(g,x,y,p.head*.55,ink);
        // 粉尘从主轨迹逐步脱落，熄灭时留下亮暗不同的零碎火星。
        for(let j=1;j<=3;j++){
            const z=p.seed+j*2.37,a=fade*(1-.22*j);
            const X=orbit[j*2]+sin(z)*j*1.15,Y=orbit[j*2+1]+(1+cos(z))*j*j*.61;
            g.globalAlpha=a*(.67+.32*cos(z*5+t*19));
            g.fillStyle=j===1?ink:j===2?color:colors[2];
            g.fillRect(X-.72,Y-.72,1.44,1.44);
            if(j===2&&p.head>6)glow(g,color,X,Y,5);
        }
    }
    g.restore();
}
// 专场提示光和引信同步出现，不往舞台上写字。按下当帧就能看到目标位置。
function targetLight(g,f,u,white,skin){
    const a=1-u,core=white?skin:'#fff7c7';
    g.save();g.translate(f.x,f.y);
    g.globalAlpha=a;
    glow(g,skin,0,0,49);star(g,0,0,13+4*cos(u*12),core);
    for(let j=0;j<7;j++){
        const z=TAU*j/7+u*1.35,r=13+u*32;
        g.globalAlpha=a*(.7+.3*cos(j*3+u*9));
        star(g,r*cos(z),r*sin(z),6*min(1,f.size/80),j%2?skin:core);
    }
    g.restore();
}
function beatingHeart(g,f,t,white){
    const fade=min(1,(2.65-t)*1.74),skin=white?'#c72065':'#ff3689';
    const beat=z=>exp(-70*(z-.81)**2)+.63*exp(-95*(z-1.06)**2)+.88*exp(-68*(z-1.69)**2);
    const size=z=>(1-exp(-5.5*max(0,z)))*(1+.102*beat(z));
    const power=beat(t),k=size(t),k0=size(t-.19);
    g.save();g.translate(f.x,f.y-10*t+9*t*t);
    g.globalAlpha=fade*(.4+.42*power);glow(g,skin,0,0,1.39*f.size);
    if(t<.32){g.globalAlpha=1-t/.32;star(g,0,0,29,white?skin:'#ffecab')}
    for(let j=0;j<2;j++){
        const tint=j?(white?'#b9299d':'#ffa8ca'):skin;
        const {points}=f.groups[j];
        for(let i=0;i<points.length;i++){
            const p=points[i];
            const x=p.dx*k,y=p.dy*k;
            g.globalAlpha=fade*(.68+.32*sin(t*17+p.phase));
            line(g,tint,1.32,x,y,p.dx*k0,p.dy*k0);
            if(f.size>80){
                const mx=(p.dx+points[(i+1)%points.length].dx)*k*.5;
                const my=(p.dy+points[(i+1)%points.length].dy)*k*.5;
                glow(g,tint,mx,my,8);disk(g,white?tint:'#ffcee8',mx,my,1.1);
            }
            glow(g,tint,x,y,(j?9:13)*(1+.23*power));
            disk(g,white?tint:'#fff6fe',x,y,1.34);
            const dust=(p.phase+t*1.6)%1;
            g.globalAlpha=fade*(1-dust)*.8;
            star(g,x+sin(p.phase*18)*dust*11,y+dust*dust*37,4,j?tint:skin);
        }
    }
    g.restore();
}
// 星雨和瀑布各自保留一套定时粒子，不依赖普通单发烟花的间隔。
function skyEffect(kind,seed,time){
    const rand=rng(seed),rain=kind===4;
    const particles=Array.from({length:rain?136:380},(_,i)=>{
        const x=rain?rand()*654-222:5+(i%95)*4.98+rand()*3;
        const delay=rain?i*.028-.48:.0011*Math.abs(x-240)+Math.floor(i/95)*1.04+rand()*.41-.22;
        return {x,delay,speed:rain?1.06+rand()*.63:.48+rand()*.31,phase:rand()*TAU,
            hue:rain?[4,5,6,7,8,10][i%6]:[8,1,2,2][i%4],large:i%5===0};
    });
    return {time,rain,particles};
}
function paintSky(g,fx,t,white,solid){
    const {rain,particles}=fx,age=t-fx.time,h=solid?476:waterline;
    const colors=white?dayPalette:burstPalette,core=white?colors[2]:'#fff5cc';
    g.save();g.lineCap='round';
    if(rain){
        for(const p of particles){
            const u=(age-p.delay)*p.speed;
            if(u<0||u>1.27)continue;
            const dx=280+70*cos(p.phase),dy=h+40;
            const x=p.x+u*dx,y=-18+u*dy,c=colors[p.hue];
            const fade=min(1,u*8,(1.27-u)*4);
            for(let j=0;j<8;j++){
                const b=j*.033;
                g.globalAlpha=fade*(1-j/8)**2;
                line(g,c,p.large?3.7:2.2,x-dx*b,y-dy*b,x-dx*(b+.034),y-dy*(b+.034));
                if(j%2===0)glow(g,c,x-dx*b,y-dy*b,10);
                rect(g,core,x-dx*b+sin(j*21+p.phase)*j,y-dy*b,1.8,1.8);
            }
            g.globalAlpha=fade;
            glow(g,c,x,y,p.large?31:21);star(g,x,y,p.large?13:5,white?c:core);
        }
    }else{
        // 金色瀑布从中央向两翼点燃。多批金丝错开坠落，后方保留细小余烬。
        for(const p of particles){
            const u=(age-p.delay)*p.speed;
            if(u<0||u>1.12)continue;
            const roof=32+9*sin(p.phase)+.048*Math.abs(p.x-240);
            const drift=7*sin(p.phase),c=colors[p.hue];
            const alpha=min(1,(1.12-u)*4.4)*(.72+.28*cos(p.phase*3+age*17));
            const x=p.x+u*drift,y=roof+u*u*h;
            const tail=max(0,u-.31),mid=(tail+u)*.5;
            g.globalAlpha=alpha*.37;
            line(g,c,p.large?2.58:1.47,p.x+tail*drift,roof+tail*tail*h,x,y);
            g.globalAlpha=alpha*.8;
            line(g,c,1,p.x+mid*drift,roof+mid*mid*h,x,y);
            g.globalAlpha=alpha;
            glow(g,c,x,y,p.large?17:10);
            if(p.large)star(g,x,y,6,core);else rect(g,core,x,y,1.4,2.2);
            for(let j=1;j<=5;j++){
                const k=u-j*.058;if(k<0)break;
                g.globalAlpha=alpha*(1-j*.14);
                const sx=p.x+drift*k+sin(j*18+p.phase)*j,sy=roof+k*k*h+cos(j*9+p.phase)*5;
                rect(g,j%2?c:core,sx,sy,1.64,1.64);
                if(j===2&&p.large)glow(g,c,sx,sy,8);
            }
        }
    }
    g.restore();
}
function paint(g,f,age,solid=false,white=false){
    const skin=white?onPaper(f.skin):f.skin;
    if(age<0){
        if(f.flight){
            const u=1+age/f.flight;
            if(u<-.00001)return;
            targetLight(g,f,u,white,skin);
            launch(g,f,.22+.72*u,solid,white,skin);
            if(f.twin)launch(g,f.twin,.22+.72*u,solid,white,white?onPaper(f.twin.skin):f.twin.skin);
        }else if(age>=-.94)launch(g,f,.94+age,solid,white,skin);
        return;
    }
    if(age>=2.65)return;
    if(f.heart){beatingHeart(g,f,age,white);return}
    if(f.kind>=9){artFire(g,f,age,white);return}
    if(f.children){
        for(const {s,delay} of f.children)if(age>=delay)paint(g,s,age-delay,solid,white);
        return;
    }
    const speed=f.kind===8?2.02:2.75;
    let k=1-exp(-age*speed);
    const cx=f.x+1.2*age*age,cy=f.y-age*13,slow=f.kind===0||f.kind===4||f.kind===8;
    g.globalAlpha=max(0,.48-.28*age);glow(g,skin,cx,cy,f.size*(.8+k*.7));
    if(age<.5){
        g.globalAlpha=1-age*2;glow(g,white?skin:'#ffceae',cx,cy,60);star(g,cx,cy,24*(1-2*age),white?skin:'#fffdef');
    }
    if(f.kind===6){silverTree(g,f,age,white,skin);return}
    for(const {points,color:tint} of f.groups){
        const color=white?onPaper(tint):tint;
        const tail=max(0,age-(slow?.58:.17));
        let k0=1-exp(-tail*speed),mid=(age+tail)*.5,km=1-exp(-mid*speed);
        g.globalAlpha=(f.flight?.84:.62)*max(0,1-age/(slow?2.2:1.58));
        g.strokeStyle=color;g.lineWidth=slow?1.03:.9;
        g.beginPath();
        for(const p of points){
            if(age>p.life)continue;
            let x=cx+k*p.dx,y=cy+k*p.dy+p.pull*age*age;
            g.moveTo(f.x+k0*p.dx+tail*tail*1.2,f.y+k0*p.dy+p.pull*tail*tail-13*tail);
            g.quadraticCurveTo(f.x+(2*km-(k0+k)/2)*p.dx,f.y+(2*km-(k0+k)/2)*p.dy+p.pull*tail*age-13*mid,x,y);
        }
        g.stroke();
        for(let i=0;i<points.length;i++){
            let p=points[i];
            if(age>=p.life)continue;
            let x=cx+k*p.dx,y=cy+k*p.dy+p.pull*age*age;
            let shimmer=.78+.22*sin(p.phase*18+age*32);
            let fade=min(1,(p.life-age)*2.4)*shimmer;
            g.globalAlpha=fade;
            const r=(i%4?6:10)*shimmer*(f.flight?1.36:1);
            glow(g,color,x,y,r);
            rect(g,white?color:'#fff6ce',x-.75,y-.8,1.55,1.55);
            if(i%8===0)star(g,x,y,3*shimmer,white?color:'#fff8e0');
            // 柳条上的独立坠火，保留暗间隙。
            if(slow||i%2===0){
                for(let j=1;j<4;j++){
                    let t=age-j*(slow?.16:.065);
                    if(t<0)break;
                    const s=1-exp(-t*speed);
                    g.globalAlpha=fade*(1-.2*j);
                    rect(g,!white&&j===1?'#ffefc8':color,f.x+p.dx*s+sin(p.phase+j)*1.2,f.y+p.dy*s-13*t+p.pull*t*t+1.5*j,1.08,1.4);
                }
            }
        }
    }
    g.globalAlpha=1;
}
// 演出队列只属于当前浏览器会话，存档只需记住控制台的选择。
function queue(v){
    const key=v.state||v;
    let s=shows.get(key);
    if(!s||s.last>v.t||s.style!==v.style||s.fest!==v.fest){
        s={last:v.t,bursts:[],step:0,next:v.t+.08,seed:509,style:v.style,fest:v.fest};
        shows.set(key,s);
    }
    s.last=v.t;
    return s;
}
function add(v,s,k,x,y,r,delay=.94){
    if(s.bursts.length>=18)s.bursts.shift();
    const f=shell(k,v.t+delay,x,y,r,v.style,++s.seed*1543,v.fest);
    s.bursts.push(f);
    return f;
}
function pick(v,s){
    return v.items.length?v.items[s.step++%v.items.length]:s.step++%15;
}
// 与 S3 的 programFor 共用编号。组件与烟花专场分别持有自己的队列。
const cardPrograms=[0,1,2,3,4,-1,-1,-1,7,-1,-1,-1,5,6,-1];
function playCard(v,s,kind,x,y,size){
    const op=cardPrograms[kind];
    if(op>=0)perform(op,v,x,y,kind,s);
    else{
        if(s.special){s.bursts.length=0;s.effect=null;s.special=false}
        add(v,s,kind,x,y,size);
        s.next=v.t+1.1;
    }
}
function paintStage(g,s,t,white,solid){
    if(s.effect){
        if(t>=s.effect.end)s.effect=null;
        else paintSky(g,s.effect,t,white,solid);
    }
    for(let i=s.bursts.length-1;i>=0;i--){
        const f=s.bursts[i],age=t-f.when;
        if(age>2.65){s.bursts.splice(i,1);continue}
        paint(g,f,age,solid,white);
    }
}
function draw(ctx,v){
    const t=v.t||0,bg=v.bg||0,s=queue(v);
    const solid=bg>=3,white=bg===4;
    // 纯色直接绘入当前画布，不申请夜景和倒影缓冲。
    const back=solid?null:(backgrounds[bg]||(backgrounds[bg]=landscape(bg)));
    const g=solid?ctx:(s.layer||(s.layer=surface()));
    g.save();
    if(solid)rect(g,window.plainColors[v.bg-3],0,0,480,480);
    else{g.drawImage(back.sky,0,0);display(g,t,back)}
    if(v.auto&&v.items.length&&t>=s.next){
        const index=s.step,kind=pick(v,s);
        let x=239+119*sin(2.51*index+1.05),y=solid?191+92*cos(1.73*index+1.4):143+55*cos(1.73*index+1.4),size=84+24*cos(index*1.4);
        playCard(v,s,kind,x,y,size);
    }
    if(bg===2)beacon(g,t);
    g.globalCompositeOperation=white?'source-over':'lighter';
    paintStage(g,s,t,white,solid);
    g.restore();
    if(solid)return;
    g.drawImage(back.shore,0,0);
    if(bg===2)glow(g,'#ffd279',345,222,23);
    if(bg===0){
        if(sin(t*4)>0)bulb(g,'#ff4045',112,199,9);
        for(let i=0;i<10;i++)rect(g,'#ffeca8',208+(t*22+13*i*i)%222,326,2,1);
    }
    ctx.save();
    ctx.drawImage(g.canvas,0,0,480,waterline,0,0,480,waterline);
    ctx.drawImage(back.sea,0,0);
    if(v.extra)ripples(ctx,t,g.canvas,back.mx);
    if(bg!==1){boat(ctx,t,0);if(bg===0)boat(ctx,t,1)}
    ctx.restore();
}
// 手动演出独占烟花专场，结束后恢复原有勾选和自动节奏。组件队列保持独立。
function perform(i,v,x=240,y=v.bg>=3?193:143,kind,s=queue(v)){
    const floor=v.bg>=3?52:0;
    s.special=true;
    s.bursts.length=0;s.effect=null;
    const fire=(k,X,Y,r,at=0,flight=.53,hue,origin=X)=>{
        const f=add(v,s,k,X,Y,r,flight+at);
        f.flight=flight;f.origin=origin;
        if(hue!==undefined){
            f.skin=burstPalette[hue];
            f.groups.forEach((group,j)=>{
                group.color=j===0?f.skin:burstPalette[j===1?(hue+1)%8:8];
                for(const p of group.points)p.life=min(2.65,p.life+.33);
            });
        }
        s.next=max(s.next,f.when+2.65);
        return f;
    };
    s.next=v.t;
    if(i===0){
        fire(kind??pick(v,s),x,y,136,0,.43,undefined,240+(x-240)*.45);
    }else if(i===1){
        fire(1,103,151+floor,85,0,.48,5,174);
        fire(1,377,142+floor,93,.33,.48,7,306);
        fire(kind??0,240,122+floor,128,.67,.54,2);
    }else if(i===2){
        for(let n=-2;n<=2;n++){
            const z=Math.abs(n);
            fire(kind??1,240+n*91,91+z*z*22+floor,81-z*9,0,.59,[7,5,2,4,0][n+2],240+n*13);
        }
    }else if(i===3){
        for(const side of [0,-1,1]){
            const f=fire(3,240+side*174,(side?133:144)+floor,side?44:126,side?.42:0,.48,undefined,240+side*91);
            f.skin='#ff3894';f.heart=true;
        }
    }else if(i===4||i===6){
        s.effect=skyEffect(i,++s.seed*1543,v.t);
        s.effect.end=s.next=v.t+(i===4?4.55:5.85);
    }else if(i===5){
        const f=fire(12,240,144+floor,163,0,.51,undefined,140);
        f.skin='#3acaff';f.twin={...f,origin:340,skin:'#ff52bd'};
    }else if(i===7){
        fire(6,98,179+floor,96,0,.44,undefined,75);
        fire(6,382,179+floor,96,0,.44,undefined,405);
        fire(7,240,112+floor,99,.6,.55);
        fire(10,157,135+floor,104,1.61,.57,undefined,109);
        fire(10,323,130+floor,104,1.97,.57,undefined,371);
        fire(8,240,112+floor,174,3.12,.58);
    }
}
function action(i,v){perform(i,v)}
function hit(x,y,v,k){
    perform(0,v,max(20,min(460,x)),max(24,min(v.bg>=3?450:275,y)),k);
}
function icon(ctx,i){
    if(cardPrograms[i]>=0){
        // 按照每段演出的绽放时刻缩绘，保留三连、齐射与星雨的构图。
        const s={bursts:[],seed:137};
        const v={bg:5,t:0,style:1};
        playCard(v,s,i,240,221,120);
        const age=[1.33,1.61,1.22,1.28,1.94,1.39,2.8,4.12][cardPrograms[i]];
        ctx.save();ctx.globalCompositeOperation='lighter';
        const scale=[.218,.167,.166,.169,.166,.192,.158,.182][cardPrograms[i]];
        ctx.translate(40,41);ctx.scale(scale,scale);ctx.translate(-240,-198);
        // 细光丝缩小为不足一像素后亮度下降，缩略图单独叠光，不影响实屏。
        const passes=[3,2,2,2,4,1,3,2][cardPrograms[i]];
        for(let k=0;k<passes;k++)paintStage(ctx,s,age,false,true);
        ctx.restore();
        return;
    }
    if(i>=9){
        const f=shell(i,0,40,[36,37,37,37,53,48][i-9],32,1,50+i);
        ctx.save();ctx.globalCompositeOperation='lighter';
        paint(ctx,f,[1.01,.83,.95,.88,1.19,1.19][i-9]);ctx.restore();
        return;
    }
    const f=shell(i,0,40,i===6?56:i===8?31:44,35,1,50+i);
    ctx.save();ctx.globalCompositeOperation='lighter';
    if(i===7){
        // 小图压低连发闪光，避免数枚子弹的高光盖住花瓣。
        for(const {s} of f.children){
            s.groups.length=1;
            s.groups[0].points=s.groups[0].points.filter((_,j)=>j%3===0);
            paint(ctx,s,.85);
        }
    }else paint(ctx,f,i===6?1.27:i===8?.72:.78);
    ctx.restore();
}
// 跨玩法的队列独立于烟花专场，不绘制底图、河面或倒影。
const globalShow={time:0,seed:831,bursts:[]};
function clearGlobalFire(){
    const s=globalShow;
    s.time=0;s.bursts.length=0;s.effect=null;s.special=false;
}
function globalFire(kind,x=240,y=150,style=1){
    if(!Number.isInteger(kind)||kind<0||kind>14)return;
    const s=globalShow;
    playCard({t:s.time,style,bg:5},s,kind,x,y,108);
    return max(6,s.next-s.time);
}
function paintGlobal(ctx,v){
    const s=globalShow;
    if(!s.bursts.length&&!s.effect)return;
    s.time+=min(.16,max(0,v.dt||0));
    const white=v.bg===4;
    ctx.save();ctx.globalCompositeOperation=white?'source-over':'lighter';
    paintStage(ctx,s,s.time,white,true);
    ctx.restore();
    if(!s.bursts.length&&!s.effect)clearGlobalFire();
}
window.shoal.fireworks={draw,hit,action,icon,globalFire,paintGlobal,clearGlobalFire};
})();
