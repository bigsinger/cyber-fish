// 从本仓库的 Canvas 绘图函数导出 S3 专用 RGB565 图包。
// 生成需要 Node.js 22.2+、playwright-core、Chrome 和微软雅黑，离线运行。
// node tools/boxart.cjs         重新生成 art/box.z
// node tools/boxart.cjs --props 只替换圣诞树和三款蛋糕
// node tools/boxart.cjs --check 仅校验成品，不需要浏览器
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const z = require('node:zlib');
const repo = path.resolve(__dirname, '..');
const target = path.join(repo, 'art', 'box.z');
const count = 180, first = 16 + 8 * count, key = 0xf81f, limit = 5 * 1024 * 1024;

// 四字节签名、解压总字节数、从偏移 12 开始的 CRC32、条目数。
// 每项为绝对偏移 u32、宽高 u16（均小端）。保留项的三个字段全零。
function pack(images) {
  const table = Buffer.alloc(first);
  table.write('BOX1');
  table.writeUInt32LE(count, 12);
  const pieces = [table];
  let at = first;
  for (let i = 0; i < count; ++i) {
    const im = images[i];
    if (!im) continue;
    const data = Buffer.from(im.pixels, 'base64');
    assert.equal(data.length, im.w * im.h * 2);
    table.writeUInt32LE(at, 16 + 8 * i);
    table.writeUInt16LE(im.w, 20 + 8 * i);
    table.writeUInt16LE(im.h, 22 + 8 * i);
    pieces.push(data);
    at += data.length;
  }
  const raw = Buffer.concat(pieces);
  raw.writeUInt32LE(raw.length, 4);
  raw.writeUInt32LE(z.crc32(raw.subarray(12)), 8);
  return z.deflateSync(raw, {level: 9});
}

function verify(data) {
  const raw = z.inflateSync(data, {maxOutputLength: limit});
  assert.equal(raw.toString('ascii', 0, 4), 'BOX1');
  assert.equal(raw.readUInt32LE(4), raw.length);
  assert.equal(raw.readUInt32LE(8), z.crc32(raw.subarray(12)));
  assert.equal(raw.readUInt32LE(12), count);
  let at = first, used = 0;
  for (let i = 0; i < count; ++i) {
    const pos = 16 + 8 * i;
    const start = raw.readUInt32LE(pos);
    const w = raw.readUInt16LE(pos + 4), h = raw.readUInt16LE(pos + 6);
    if (i === 49 || i === 99 || i >= 147) {
      assert.equal(start + w + h, 0);
      continue;
    }
    if (i === 38) assert.ok(w === h && w === 184, "圣诞树尺寸异常");
    if (i >= 144) assert.ok(w === h && w === [114,134,178][i-144], "蛋糕尺寸异常");
    ++used;
    assert.ok(w && h && w <= 240 && h <= 240 && at === start, '索引异常 ' + i);
    // 点缀按可见像素验收，透明边距不计入屏占比。
    const extent = i === 38 ? 160 : i >= 144 ? [80,120,160][i-144] : 0;
    let opaque = 0, lo = 240, hi = -1;
    for (let j = 0; j < w * h; ++j) {
      if (raw.readUInt16LE(at + 2 * j) === key) continue;
      ++opaque;
      if (extent) {
        const coord = i === 38 ? Math.floor(j / w) : j % w;
        lo = Math.min(lo, coord);
        hi = Math.max(hi, coord);
      }
    }
    if (extent) assert.ok(Math.abs(hi - lo + 1 - extent) <= 1, '点缀可见尺寸异常 ' + i);
    assert.ok(opaque > 10 && (i < 12 ? opaque === w * h : opaque < w * h), '透明色异常 ' + i);
    at += w * h * 2;
  }
  assert.equal(at, raw.length);
  console.log(used + ' 张，解压 ' + raw.length + ' B，zlib ' + data.length + ' B，CRC32 ' + raw.readUInt32LE(8).toString(16));
}

// 仅在构建进程内挂接绘图入口，不修改离线原型或在板子上装浏览器引擎。
function script(name, additions) {
  const text = fs.readFileSync(path.join(repo, '..', 'docs', 'prototype', name + '.js'), 'utf8');
  if (name === 'decor') {
    const end = text.indexOf('function decorMenu(');
    assert.ok(end > 0, '缺少点缀绘制函数');
    return text.slice(0, end) + '\nwindow.still.decor = propArt;';
  }
  if (!additions) return text;
  const end = text.lastIndexOf('})();');
  assert.ok(end > 0, '原型模块结构已变更 ' + name);
  return text.slice(0, end) + '\nwindow.still.' + name + ' = ' + additions + ';\n' + text.slice(end);
}

async function draw() {
  const {chromium} = require('playwright-core');
  const browser = await chromium.launch({
    executablePath: process.env.CHROME_PATH || undefined, headless: true,
    args: ['--disable-gpu', '--disable-background-networking', '--disable-lcd-text']
  });
  try {
    const page = await browser.newPage({offline: true, locale: 'zh-CN'});
    await page.evaluate(() => { window.still = {}; window.shoal = {}; });
    const add = (name, helpers) => page.addScriptTag({content: script(name, helpers)});
    if(process.argv.includes('--props')){
      await add('decor');
      return await page.evaluate(illustrations,true);
    }
    await add('fireworks');
    // 直接调用节日装饰的绘图层，排除盖在底图上的整片渐变色雾。
    await add('festivals', '(ctx,id) => [spring,winter,autumn,birthday,national][id](ctx)');
    await add('decor');
    await add('farm', `{
      backdrop(ctx, bg) {
        scenery({bg, style:0, t:1});
        ctx.drawImage(g.canvas, 0, 0);
      },
      seed(ctx, id) {
        color = palette(0, 0);
        ctx.imageSmoothingEnabled = false;
        ctx.drawImage(sprite(id, 1), 0, 0, 42, 42);
      },
      soil(ctx) {
        g = ctx; color = palette(0, 0); g.translate(-28, -124); plots(true);
      },
      chick(ctx) {
        g = ctx; back = {bg:3}; hen(9, 16, .04, 1);
      }
    }`);
    await add('cats', `{
      room(ctx, bg) { g = ctx; interior({bg, t:1}); },
      pet(ctx, id, pose) {
        g = ctx;
        const nap = +(pose === 1), jump = +(pose === 2);
        cat(id, jump * .83, 0, nap, nap, 0, jump, jump, jump);
      },
      toy(ctx, id) {
        g = ctx;
        if (id === 141) yarn(12,12,10,0);
        if (id === 142) bowl(16,10,.59);
        if (id === 143) { g.scale(.52,.52); g.translate(-336,-4); chime(.2); }
      }
    }`);
    await add('dogs', `{
      field(ctx, bg) { c = ctx; meadow(bg, 1); },
      pet(ctx, id, pose) {
        c = ctx;
        const nap = +(pose === 1), jump = +(pose === 2);
        dog(id, jump * .92, 0, nap, jump, nap * .85, jump, jump * .68);
        if (nap) for (const side of [-1,1]) paw(side*21,-2,coats[id][3],0);
      },
      toy(ctx, id) {
        c = ctx;
        if (id === 136) butterfly(12,11,0,.82,1.57);
        if (id === 137) disc(19,8,.54,-.085);
        if (id === 138) ball(10,10,.63,.22);
        if (id === 139) bone(16,10,.51,-.18);
        if (id === 140) heart(11,10,.74);
      }
    }`);
    // 静态星图取标准星等，不把动画中某一帧的闪烁强度固化到图包。
    await add('space', '(ctx, id) => constellation(ctx, id, 180,112,320,184,tones[0],null)');
    return await page.evaluate(illustrations);
  } finally {
    await browser.close();
  }
}

// 此函数在空白页面运行。只导出生成的离屏像素，无窗口截屏。
async function illustrations(onlyProps=false) {
  const images = [];
  const surface = (width, height) => {
    const canvas = Object.assign(document.createElement('canvas'), {width, height});
    const ctx = canvas.getContext('2d', {willReadFrequently: true});
    ctx.lineCap = ctx.lineJoin = 'round';
    return ctx;
  };
  function add(id,w,h,scale,fn) {
    const hi = surface(w*scale, h*scale);
    const opaque = id < 12;
    const glow = (id >= 12 && id <= 17) || (id >= 50 && id <= 98);
    const overlay = id >= 44 && id <= 48;
    // 星光、文字和烟花在黑底上保留抗锯齿与衰减，纯黑处挖空。
    if (glow) hi.fillRect(0,0,w*scale,h*scale);
    hi.save();
    fn(hi);
    hi.restore();
    const ctx = surface(w,h);
    ctx.imageSmoothingQuality = 'high';
    ctx.drawImage(hi.canvas, 0,0,w,h);
    const rgba = ctx.getImageData(0,0,w,h).data;
    let bytes = '';
    for (let p=0; p<w*h; ++p) {
      const [r,g,b,a] = [rgba[p*4],rgba[p*4+1],rgba[p*4+2],rgba[p*4+3]];
      const pixel = (r>>3)<<11 | (g>>2)<<5 | (b>>3);
      const cutoff = overlay ? 88 : 103;
      const blank = !opaque && (a < cutoff || (glow && Math.max(r,g,b) < (id < 18 ? 27 : 8)));
      const n = blank ? 0xf81f : pixel === 0xf81f ? 0xf81e : pixel;
      bytes += String.fromCharCode(n&255, n>>8);
    }
    images[id] = {w,h,pixels:btoa(bytes)};
  }
  for(let i=0;i<(onlyProps?1:6);i++){
    const width=i===0?184:80;
    add(38+i,width,width,2,ctx => {
      const ratio=(i===0?1.57:1.59)*width/80;
      ctx.translate(width,width*1.075); ctx.scale(ratio,ratio); still.decor(ctx,i,.15,false);
    });
  }
  // 保留旧编号。三款蛋糕按面板实际尺寸导出，绘制时无需再缩放。
  for (let i=6; i<9; ++i) {
    const w=[114,134,178][i-6];
    add(144+i-6,w,w,4,ctx=>{
      ctx.translate(2*w,2*w); ctx.scale(w/25,w/25); still.decor(ctx,i,0,false);
    });
  }
  if(onlyProps)return images;
  for (let bg=0; bg<3; ++bg) {
    add(bg,240,240,2,ctx => shoal.fireworks.draw(ctx,{bg,style:1,extra:true,items:[],auto:false,state:{},t:1,fest:0}));
    add(3+bg,240,240,1,ctx => still.farm.backdrop(ctx,bg));
    add(6+bg,240,240,2,ctx => still.cats.room(ctx,bg));
    add(9+bg,240,240,2,ctx => still.dogs.field(ctx,bg));
  }

  for (let i=0; i<6; ++i) {
    add(12+i,40,40,2,ctx => shoal.fireworks.icon(ctx,i));
    add(18+i,42,42,1,ctx => { ctx.scale(.525,.525); shoal.farm.icon(ctx,i); });
    add(128+i,42,42,1,ctx => still.farm.seed(ctx,i));
  }
  for (let i=0; i<5; ++i) add(44+i,240,240,2,ctx => still.festivals(ctx,i));

  // 猫、狗逐只求三个姿态的公共比例，统一脚底锚点，尾巴、耳尖和抬爪均不裁切。
  for (let pet=0; pet<14; ++pet) {
    const frames = [];
    let left=0, right=0, ratio=1;
    for (let pose=0; pose<3; ++pose) {
      const src=surface(512,420);
      src.save(); src.translate(256,350); src.scale(2.4,2.4);
      if (pet<6) still.cats.pet(src,pet,pose);
      else still.dogs.pet(src,pet-6,pose);
      src.restore();
      const pixels = src.getImageData(0,0,512,420).data;
      let top=420, bottom=0;
      for (let i=0; i<pixels.length; i+=4) {
        if (pixels[i+3] < 40) continue;
        const x=(i/4)%512, y=Math.floor(i/2048);
        top=Math.min(top,y);
        bottom=Math.max(bottom,y+1);
        left=Math.max(left,256-x);
        right=Math.max(right,x+1-256);
      }
      if (!top || !bottom || left>=256 || right>=256 || bottom>=420) throw new Error('角色出界 '+pet);
      const height=pose===1 ? 62 : 90;
      ratio=Math.min(ratio,(height-4)/(bottom-top));
      frames.push({src,bottom,height});
    }
    ratio=Math.min(ratio,86/(left+right));
    const anchor=Math.min(88-right*ratio, Math.max(2+left*ratio,45));
    frames.forEach(({src,bottom,height},pose) => {
      add([24,100,114][pose]+pet,90,height,1,ctx => {
        ctx.imageSmoothingQuality='high';
        ctx.drawImage(src.canvas,anchor-256*ratio,height-2-bottom*ratio,512*ratio,420*ratio);
      });
    });
  }

  // 独立字图用于认星时隐藏答案，镜像时仍保持文字正向。
  await document.fonts.ready;
  function caption(ctx,card) {
    ctx.textAlign='center'; ctx.textBaseline='middle';
    const line=(str,size,y,color,bold,font='Microsoft YaHei')=>{
      ctx.font=(bold?'bold ':'')+(size*2)+'px "'+font+'", sans-serif';
      ctx.fillStyle=color;
      ctx.fillText(str,228,y*2,444);
    };
    if (!card) {
      line('猜猜这是哪个星座',15,13,'#f7fcff',true);
      line('点击画面揭晓答案',12,33,'#91cbff',false);
      return;
    }
    line(card.name,14,7.6,'#f7fcff',true);
    line(card.alias?card.en+' · '+card.alias:card.en,10.5,21.4,'#91cbff',true,'Segoe UI');
    line(card.tip,11.5,35,'#ecf5ff',false);
  }
  // 旧版读取固定的 24 对图块。新版在应用内直接按矢量表绘制 88 张图。
  if (shoal.space.cards.length!==88) throw new Error('星座图数异常');
  shoal.space.cards.slice(0,24).forEach((card,i)=>{
    // 星图单独用四倍分辨率采样，保持斜线和星核在 RGB565 下的连续性。
    add(50+i,180,112,4,ctx=>{ ctx.scale(2,2); still.space(ctx,i); });
    add(74+i,228,44,2,ctx=>caption(ctx,card));
  });
  add(98,228,44,2,ctx=>caption(ctx,null));

  // 素色田块、小鸡、蝴蝶、飞盘、网球、骨头、爱心、毛线球、猫粮碗与风铃。
  add(134,43,29,1,still.farm.soil);
  add(135,18,18,1,still.farm.chick);
  [[24,20],[38,16],[20,20],[32,20],[22,18],[24,24],[32,20],[26,78]].forEach(([w,h],i)=>{
    add(136+i,w,h,2,ctx=>{
      ctx.scale(2,2);
      (i<5?still.dogs:still.cats).toy(ctx,136+i);
    });
  });
  return images;
}

(async () => {
  if (process.argv.includes('--check')) {
    verify(fs.readFileSync(target));
    return;
  }
  const images=await draw();
  if(process.argv.includes('--props')){
    // 单独更新四件点缀，保留其他图片的原始像素，避免浏览器与字体版本影响无关图层。
    const raw=z.inflateSync(fs.readFileSync(target),{maxOutputLength:limit});
    assert.equal(raw.readUInt32LE(8),z.crc32(raw.subarray(12)));
    for(let i=0;i<count;i++){
      if([38,144,145,146].includes(i))continue;
      const p=16+8*i,at=raw.readUInt32LE(p),w=raw.readUInt16LE(p+4),h=raw.readUInt16LE(p+6);
      images[i]=at?{w,h,pixels:raw.subarray(at,at+w*h*2).toString('base64')}:null;
    }
  }
  const archive=pack(images);
  verify(archive);
  fs.writeFileSync(target, archive);
})().catch(e=>{ console.error(e); process.exitCode=1; });
