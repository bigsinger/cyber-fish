"""借助个人版绘制器生成网页图鉴，全程在本地处理。

先运行 art/pack-pets.py 生成 src/petdata.h。再执行
python art/local-icons.py --out <输出目录>
将四张透明 PNG 写入指定目录的 web 子目录，不改动源图集。
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]


def render(folder):
    import imageio_ffmpeg

    # 仅复制编译所需的头文件，不执行素材目录中的外部程序。
    for name in ('petart.h', 'petdata.h', 'smallpet.h'):
        shutil.copyfile(ROOT / 'src' / name, folder / name)
    shutil.copyfile(ROOT / 'art' / 'local-icons.cpp', folder / 'local-icons.cpp')
    env = os.environ.copy()
    if not shutil.which('cl'):
        try:
            from setuptools._distutils._msvccompiler import _get_vc_env
            env.update({k.upper(): v for k, v in _get_vc_env('x86_amd64').items()})
        except (ImportError, AttributeError):
            raise SystemExit('请在 Visual Studio 的 x64 开发人员命令提示符中运行，或安装 setuptools。')
    env['TEMP'] = env['TMP'] = str(folder)
    compiler = shutil.which('cl.exe', path=env.get('PATH'))
    if not compiler:
        raise SystemExit('请安装 Visual Studio 的 C++ 桌面开发组件。')
    subprocess.run([compiler, '/O2', '/EHsc', '/nologo', '/utf-8', '/D_CRT_SECURE_NO_WARNINGS',
                    'local-icons.cpp', '/Felocal-icons.exe'], cwd=folder, env=env, check=True)
    subprocess.run([str(folder / 'local-icons.exe')], cwd=folder, env=env, check=True)
    subprocess.run([imageio_ffmpeg.get_ffmpeg_exe(), '-loglevel', 'error',
                    '-f', 'rawvideo', '-vcodec', 'rawvideo', '-pixel_format', 'rgba',
                    '-video_size', '896x64', '-i', 'sheet.rgba', '-compression_level', '9',
                    '-start_number', '0', 'pets%d.png'], cwd=folder, env=env, check=True)


def build(out):
    if not (ROOT / 'src' / 'petdata.h').is_file():
        raise SystemExit('没有找到个人版宠物数据，请先运行 art/pack-pets.py。')
    web = out / 'web'
    web.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='icons-') as tmp:
        folder = Path(tmp)
        render(folder)
        for i in range(4):
            image = folder / ('pets%d.png' % i)
            target = web / image.name
            if target.is_symlink():
                raise SystemExit('图鉴输出文件不能是符号链接。')
            # 相同的图鉴保留原有文件和时间戳。
            if target.is_file() and image.read_bytes() == target.read_bytes():
                print('内容一致，已保留', target)
                continue
            if target.exists() and target.resolve().parent == (ROOT / 'web').resolve():
                raise SystemExit('仓库中已有不同图鉴，请把 --out 改为外部目录后再核对。')
            shutil.copyfile(image, target)
            print('已生成', target)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description='生成个人版网页宠物图鉴。')
    cli.add_argument('--out', type=Path, required=True, help='输出根目录，下设 web 子目录。')
    build(cli.parse_args().out.resolve())
