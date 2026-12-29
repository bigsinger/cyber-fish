"""生成离线试玩透明前景，或使用 --live 生成实机控制台 240×240 原色绘制模块。"""
import argparse
import base64
import os
import re
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT.parent / "docs/prototype/worlds.js"

WRAPPER = """// 由 tools/worldview.py 生成，绘图源码在 src/worlddraw.h。仅用于离线试玩。
(()=>{
 'use strict';
 const shoal=window.shoal||(window.shoal={});
 const tile=document.createElement('canvas');tile.width=tile.height=240;
 const ctx=tile.getContext('2d');
 let engine,frame;
 function ready(){
  if(engine)return;
  const bytes=Uint8Array.from(atob('MODULE'),c=>c.charCodeAt(0));
  engine=new WebAssembly.Instance(new WebAssembly.Module(bytes),{env:{sin:Math.sin,cos:Math.cos,fmod:(x,y)=>x%y}}).exports;
  frame=new ImageData(new Uint8ClampedArray(engine.memory.buffer,engine.frameAddress(),240*240*4),240,240)
 }
 function draw(c,mode,bg,style,extra,mask,t,op=-1,age=90,x=120,y=76,target=-1){
  ready();engine.draw(mode,bg,style,(+extra)|((target+1)<<1),mask,t,op,age,x,y);
  ctx.putImageData(frame,0,0);
  c.save();c.imageSmoothingEnabled=style!==1;c.drawImage(tile,0,0,480,480);c.restore()
 }
 function companion(c,k,x,y,w,h,style=0,flip=false,turn=0,t=performance.now()/1000){
  ready();engine.pet(k,Math.round(w/2),Math.round(h/2),style,+flip,turn,t);
  const r=Math.min(120,Math.ceil(Math.max(w,h)/4)+5);
  ctx.putImageData(frame,0,0,119-r,119-r,2*r+2,2*r+2);
  c.save();c.imageSmoothingEnabled=style!==1;
  c.drawImage(tile,120-r,120-r,2*r,2*r,x-2*r,y-2*r,4*r,4*r);c.restore()
 }
 function accent(c,k,x,y,t,tap=0){
  ready();engine.accent(k,t,tap);
  const rx=k>=40?112:k>=21?100:50,ry=k>=40?50:rx;
  ctx.putImageData(frame,0,0,119-rx,119-ry,2*rx+2,2*ry+2);
  c.drawImage(tile,120-rx,120-ry,2*rx,2*ry,x-2*rx,y-2*ry,4*rx,4*ry)
 }
 function hitPet(x,y){ready();return engine.hitPet(Math.round(x),Math.round(y))}
 shoal.worlds={draw,companion,accent,hitPet}
})();
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='只检查生成脚本是否已同步')
    parser.add_argument('--live', action='store_true', help='生成实机预览 web/worldlive.js')
    parser.add_argument('--modules', action='store_true', help='同时生成公共预览、八个原生 view.bin 和校验表')
    parser.add_argument('--out', type=Path, help='覆盖输出路径，可在临时目录验证构建')
    args = parser.parse_args()
    if args.modules and (args.out or not args.live):
        parser.error('--modules 需要 --live，且不能与 --out 同用')
    output = args.out or (ROOT / 'web/worldlive.js' if args.live else OUTPUT)
    extra = []
    if args.live:
        source = (ROOT/'src/boxgame.h').read_text('utf8')
        table = source.split('constexpr PropBounds propBounds[]=', 1)[1].split(';', 1)[0]
        heights = re.findall(r'\{\s*\d+\s*,\s*(\d+)\s*\}', table)
        # 30、31 是用户上传的图片槽，固件直接回退到逐帧预览。
        if len(heights) != 44:
            raise ValueError('请核对动态点缀与固件边界表')
        extra = ['-DWORLDLIVE=1', '-Wl,-z,stack-size=16384',
                 '-DWORLD_PROP_RANGES=' + ''.join(table.split()),
                 '-DWORLD_PROP_WIDTHS=' + source.split('constexpr uint8_t propWidths[]=', 1)[1].split(';', 1)[0]]
    zig = os.getenv('ZIG') or shutil.which('zig')
    if not zig:
        import ziglang
        zig = str(Path(ziglang.__file__).parent / ('zig.exe' if os.name == 'nt' else 'zig'))
    with tempfile.TemporaryDirectory(prefix='worldview-') as folder:
        env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(Path(folder)/'zig-cache'),
                   ZIG_LOCAL_CACHE_DIR=str(Path(folder)/'zig-local'))
        command = [zig, 'c++', '-target', 'wasm32-freestanding', '-std=c++14', '-Oz',
                        '-ffreestanding', '-mbulk-memory', '-nostdlib', '-fno-exceptions',
                        '-fno-rtti', '-fno-threadsafe-statics', '-Wl,--no-entry', '-Wl,--strip-all',
                   '-I'+str(ROOT/'web/viewer/include'), '-I'+str(ROOT/'src'), *extra]
        subprocess.run([*command, str(ROOT/'tools/worldview.cpp'), '-o', 'worlds.wasm'],
                       cwd=folder, env=env, check=True)
        if args.modules:
            from worldmodules import generate
            generate(ROOT, Path(folder), env, command, args.check)
        data = Path(folder, 'worlds.wasm').read_bytes()
    wrapper = "const worldWasm='MODULE';\n" if args.live else WRAPPER
    src = wrapper.replace('MODULE', base64.b64encode(data).decode('ascii')).encode('utf8')
    if args.check:
        if not output.exists() or src != output.read_bytes():
            raise SystemExit('前景脚本与代码不同步，请使用与打包相同的 Zig 运行 tools/worldview.py' + (' --live' if args.live else ''))
    else:
        output.write_bytes(src)
    print(f'前景绘制模块 {len(data)} B，{output.name} {len(src)} B')


if __name__ == '__main__':
    main()
