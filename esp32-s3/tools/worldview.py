"""把固件动态前景编成单个可在 file:// 下使用的离线脚本。"""
import argparse
import base64
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "docs/prototype/worlds.js"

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
 function draw(c,mode,bg,style,extra,mask,t,op=-1,age=90,x=120,y=76){
  ready();engine.draw(mode,bg,style,+extra,mask,t,op,age,x,y);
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
  ctx.putImageData(frame,0,0,69,69,102,102);
  c.drawImage(tile,70,70,100,100,x-100,y-100,200,200)
 }
 shoal.worlds={draw,companion,accent}
})();
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='只检查生成脚本是否已同步')
    args = parser.parse_args()
    zig = os.getenv('ZIG') or shutil.which('zig')
    if not zig:
        import ziglang
        zig = str(Path(ziglang.__file__).parent / ('zig.exe' if os.name == 'nt' else 'zig'))
    with tempfile.TemporaryDirectory(prefix='worldview-') as folder:
        env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(Path(folder)/'zig-cache'),
                   ZIG_LOCAL_CACHE_DIR=str(Path(folder)/'zig-local'))
        subprocess.run([zig, 'c++', '-target', 'wasm32-freestanding', '-std=c++14', '-Oz',
                        '-ffreestanding', '-mbulk-memory', '-nostdlib', '-fno-exceptions',
                        '-fno-rtti', '-fno-threadsafe-statics', '-Wl,--no-entry', '-Wl,--strip-all',
                        '-I'+str(ROOT/'web/viewer/include'), '-I'+str(ROOT/'src'),
                        str(ROOT/'tools/worldview.cpp'), '-o', 'worlds.wasm'],
                       cwd=folder, env=env, check=True)
        data = Path(folder, 'worlds.wasm').read_bytes()
    src = WRAPPER.replace('MODULE', base64.b64encode(data).decode('ascii')).encode('utf8')
    if args.check:
        if not OUTPUT.exists() or src != OUTPUT.read_bytes():
            raise SystemExit('前景脚本与代码不同步，请使用与打包相同的 Zig 运行 tools/worldview.py')
    else:
        OUTPUT.write_bytes(src)
    print(f'前景绘制模块 {len(data)} B，试玩脚本 {len(src)} B')


if __name__ == '__main__':
    main()
