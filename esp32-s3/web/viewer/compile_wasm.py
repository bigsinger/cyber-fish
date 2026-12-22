"""S3 和 C3 共用浏览器预览的独立编译入口。"""
import gzip
import os
from pathlib import Path
import shutil
import subprocess
import zopfli.gzip


def compile_viewer(here, root, target, flags=()):
    zig = os.getenv('ZIG') or shutil.which('zig')
    if not zig:
        import ziglang
        zig = str(Path(ziglang.__file__).parent / ('zig.exe' if os.name == 'nt' else 'zig'))
    env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(root/'zig-cache'), ZIG_LOCAL_CACHE_DIR=str(root/'zig-local'))
    subprocess.run([zig,'c++','-target','wasm32-freestanding','-std=c++14','-Oz','-ffreestanding',
                    *flags,'-mbulk-memory','-nostdlib','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics',
                    '-Wl,--no-entry','-Wl,--strip-all','-I.', '-I'+str(here/'include'), str(here/'viewer.cpp'),
                    '-o','viewer.wasm'],cwd=target,env=env,check=True)
    data = (target/'viewer.wasm').read_bytes()
    compressed = zopfli.gzip.compress(data,numiterations=8)
    assert gzip.decompress(compressed)==data
    print(f'WebAssembly {len(data)} B，压缩 {len(compressed)} B', flush=True)
    return data,compressed
