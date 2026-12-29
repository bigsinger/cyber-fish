r"""S3 原生玩法和当前通用场景串口和局域网预览对照测量。

在本目录执行。安装 pyserial、Node.js 20+ 和 playwright-core，并配置 CHROME_PATH。
python s3-benchmark.py --url http://<设备IPv4> --port <S3串口> --out E:\temp\s3-run
可选 --modes 0,3,4,6,7,8，只测一轮时指定 --solo（独立运行）或 --preview（预览）。
0 至 8 对应原生渲染器。单独使用 --modes 9 只测当前已打开的 SCN3 场景，不切换槽位。启用访问码的设备可用环境变量 CYBERBOX_PIN。
使用该板的原生 USB 串口，关闭其他串口监视器及客户端。地址和串口须属于同一台 S3。
只读串口，网页会临时切换玩法，结束尝试切回。切换会重新开始自动轮换的计时。
本脚本不上传固件，不触发互动，不写音频，不修改屏幕、网络或时钟设置。

输出 <前缀>.json 和 <前缀>-usb.txt。按 JSON 的 start、end 毫秒时间戳对齐串口行。
每条串口记录约覆盖 2.6 秒。评估稳态时应剔除开头跨越玩法切换的采样。
其他字段见同目录 s3-benchmark.cjs。串口只保存帧率统计与复位标记。
"""
import argparse
import os
from pathlib import Path
import re
import subprocess
import threading
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--url', required=True, help='同一设备控制台的 HTTP 地址')
    parser.add_argument('--port', required=True, help='S3 原生 USB 串口')
    parser.add_argument('--out', required=True, type=Path, help='结果文件前缀，请指定新路径')
    parser.add_argument('--modes', default='0,1,2,3,4,5,6,7,8', help='玩法编号，逗号分隔')
    parser.add_argument('--seconds', type=float, help='预览采样秒数，默认 9.2，允许 6 至 120')
    phase = parser.add_mutually_exclusive_group()
    phase.add_argument('--solo', action='store_true')
    phase.add_argument('--preview', action='store_true')
    args = parser.parse_args()
    if not re.fullmatch(r'9|[0-8](,[0-8])*', args.modes):
        parser.error('玩法编号应为 0 至 8，或单独指定 9')
    if not re.fullmatch(r'http://(?:[0-9]{1,3}\.){3}[0-9]{1,3}/?', args.url):
        parser.error('请指定设备的 HTTP 局域网 IPv4 地址，省略端口和路径')
    import serial
    from serial.tools import list_ports

    if not any(port.device == args.port and (port.vid, port.pid) == (0x303A, 0x1001)
               for port in list_ports.comports()):
        parser.error('未找到指定的 Espressif 原生 USB 串口')
    prefix = os.fspath(args.out.resolve())
    log = Path(prefix + '-usb.txt')
    if log.exists() or Path(prefix + '.json').exists():
        parser.error('输出已存在，请更换 --out')
    log.parent.mkdir(parents=True, exist_ok=True)
    cmd = ['node', str(Path(__file__).with_suffix('.cjs')), '--url', args.url,
           '--out', prefix, '--modes', args.modes]
    if args.seconds is not None:
        if args.solo or not 6 <= args.seconds <= 120:
            parser.error('--seconds 仅用于预览，范围为 6 至 120 秒')
        cmd.extend(['--seconds', str(args.seconds)])
    if args.solo:
        cmd.append('--solo')
    if args.preview:
        cmd.append('--preview')

    port = serial.Serial(port=None, baudrate=115200, timeout=.45)
    port.port, port.dtr, port.rts = args.port, True, False
    stop, ready, failed = threading.Event(), threading.Event(), threading.Event()

    def scan():
        try:
            with log.open('x', encoding='utf8', newline='\n') as output:
                while not stop.is_set():
                    line = port.readline().decode('utf8', 'replace').strip()
                    if line.startswith('Lagoon S3 | fps='):
                        ready.set()
                    elif line.startswith(('Guru', 'Brownout', 'rst:', 'ESP-ROM')):
                        line = line.split(' ', 1)[0].split(':', 1)[0]
                    else:
                        continue
                    print(int(time.time() * 1000), line, file=output, flush=True)
        except (serial.SerialException, OSError):
            failed.set()
            ready.set()

    with port:
        thread = threading.Thread(target=scan, daemon=True)
        thread.start()
        try:
            if not ready.wait(12) or failed.is_set():
                parser.error('指定串口没有赛博盒子 S3 的帧率报告，未切换玩法')
            scratch = os.fspath(log.parent)
            code = subprocess.call(cmd, env=dict(os.environ, TMP=scratch, TEMP=scratch, TMPDIR=scratch))
            time.sleep(2)
        finally:
            stop.set()
            thread.join(2)
        if failed.is_set():
            parser.error('串口采样中断，请检查 USB 连接')
    return code


if __name__ == '__main__':
    raise SystemExit(main())
