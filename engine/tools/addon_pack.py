"""生成可直接上传的 API 1 扩展插件包。只用 Python 标准库。

从仓库根目录打包示例
    python engine/tools/addon_pack.py engine/plugins/examples/life.focus -o packages/addons

可以一次传入多个源目录。默认在每个源目录旁生成 <插件 ID>.zip。
只打包 manifest.json、main.lua、ui.json 和 assets/ 下的资源。
"""
import argparse
import io
import json
import re
import zipfile
from pathlib import Path

LIMITS = {'manifest.json': 1536, 'main.lua': 12288, 'ui.json': 4096}
CAPS = {'timer', 'settings', 'message.show', 'sound.play', 'radio.control', 'http.get', 'theme.read'}


def check(ok, message):
    if not ok:
        raise ValueError(message)


def text(value, limit, empty=False):
    return (isinstance(value, str) and (empty or bool(value)) and
            len(value.encode()) <= limit and not re.search(r'[\x00-\x1f]', value))


def unique(pairs):
    result = dict(pairs)
    check(len(result) == len(pairs), 'JSON 中存在重复字段')
    return result


def decode(data, name):
    s = data.decode('utf-8')
    check(not re.search(r'[\x00-\x08\x0b\x0c\x0e-\x1f]', s), name + ' 含非法控制字符')
    if name == 'main.lua':
        check(not s.startswith('\ufeff'), 'Lua 脚本请保存为 UTF-8 无 BOM')
        return None
    # 与设备端 JSON 资源预算相同，忽略字符串中的标点。
    plain = re.sub(r'"(?:[^"\\]|\\.)*"', '', s)
    check(sum(plain.count(c) for c in ',[{') <= 150, name + ' 字段过多')
    depth = 0
    for c in plain:
        depth += int(c in '[{') - int(c in ']}')
        check(depth <= 7, name + ' 嵌套过深')
    check('\\u0000' not in s, name + ' 含空字符')
    obj = json.loads(s, object_pairs_hook=unique)
    check(isinstance(obj, dict), name + ' 需要 JSON 对象')
    return obj


def manifest(data):
    m = decode(data, 'manifest.json')
    app = m.get('id')
    check(text(app, 47) and re.fullmatch('[a-z][a-z0-9.-]*', app) and '..' not in app
          and app not in ('voice', 'radio', 'constructor', 'prototype'), '插件 ID 无效或保留')
    check(text(m.get('name'), 72) and text(m.get('version'), 24)
          and text(m.get('description', ''), 192, True), '请检查名称、版本和简介')
    check(type(m.get('api')) is int and m['api'] == 1 and m.get('entry') == 'main.lua'
          and m.get('ui') == 'ui.json', '需要 API 1，入口 main.lua，面板 ui.json')
    caps = m.get('requires')
    check(isinstance(caps, list) and all(isinstance(c, str) and c in CAPS for c in caps)
          and len(set(caps)) == len(caps), 'requires 应为支持的能力列表，不可重复')
    if 'http.get' in caps:
        hosts = m.get('hosts')
        check(isinstance(hosts, list) and 1 <= len(hosts) <= 3, 'hosts 需要 1 至 3 个主机名')
        for host in hosts:
            check(text(host, 79) and re.fullmatch(r'[a-z0-9-]+(?:\.[a-z0-9-]+)*\.[a-z][a-z0-9-]*', host)
                  and host.split('.')[-1] not in ('local', 'localhost'), 'hosts 主机名无效')
    else:
        check('hosts' not in m, '需要声明 http.get 后才可指定 hosts')
    return app, caps


def controls(data, caps):
    fields = decode(data, 'ui.json').get('controls')
    check(isinstance(fields, list) and len(fields) <= 10, 'controls 最多包含 10 项控件')
    keys = set()
    for f in fields:
        check(isinstance(f, dict) and text(f.get('label'), 64), '控件必须有有效的 label')
        key, kind, default = f.get('key'), f.get('type'), f.get('default')
        check(text(key, 24) and re.fullmatch('[a-z][a-z0-9_-]*', key) and key not in keys
              and key not in ('constructor', 'prototype'), '控件 key 无效或重复')
        keys.add(key)
        if kind == 'button':
            continue
        check('settings' in caps, '可配置控件必须声明 settings 能力')
        if kind == 'number':
            lo, hi = f.get('min'), f.get('max')
            valid = all(type(n) is int for n in (lo, hi, default)) and -100000000 <= lo <= default <= hi <= 100000000
        elif kind == 'switch':
            valid = type(default) is bool
        elif kind == 'text':
            valid = text(default, 96, True)
        elif kind == 'select':
            options = f.get('options')
            valid = (isinstance(options, list) and 1 <= len(options) <= 12
                     and all(text(opt, 48) for opt in options) and default in options)
        else:
            raise ValueError(key + ' 控件类型不支持')
        check(valid, key + ' 默认值或取值范围有误')


def build(source, store=False):
    root = Path(source)
    check(root.is_dir() and not root.is_symlink(), '请选择插件源目录')
    files = {}

    def add(p, limit):
        name = p.relative_to(root).as_posix()
        check(text(name, 64) and not re.search(r'[\\:]|\.\.', name), '资源路径无效或过长')
        check(not p.is_symlink() and p.is_file(), '缺少文件或存在符号链接 ' + name)
        check(len(files) < 15, '每包最多 15 个文件')
        check(p.stat().st_size <= limit, name + ' 超过 ' + str(limit) + ' 字节')
        data = p.read_bytes()
        check(0 < len(data) <= limit, name + ' 不可为空或超限')
        files[name] = data

    for name, limit in LIMITS.items():
        add(root / name, limit)
    app, caps = manifest(files['manifest.json'])
    controls(files['ui.json'], caps)
    decode(files['main.lua'], 'main.lua')
    assets = root / 'assets'
    check(not assets.is_symlink(), 'assets 不允许为符号链接')
    if assets.exists():
        check(assets.is_dir(), 'assets 必须为目录')
        for p in sorted(assets.rglob('*')):
            check(not p.is_symlink(), 'assets 内不可包含符号链接')
            if not p.is_dir():
                add(p, 65536)
    check(sum(map(len, files.values())) <= 131072, '解压后最多 128 KiB')
    raw = io.BytesIO()
    with zipfile.ZipFile(raw, 'w', allowZip64=False) as z:
        for name, data in files.items():
            # 固定顺序、文件时间和权限，避免打包用户和本机路径出现在 ZIP。
            entry = zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0))
            entry.create_system = 3
            entry.external_attr = 0o100644 << 16
            z.writestr(entry, data, zipfile.ZIP_STORED if store else zipfile.ZIP_DEFLATED, compresslevel=9)
    check(raw.tell() <= 98304, 'ZIP 最多 96 KiB')
    return app, raw.getvalue()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('sources', nargs='+', type=Path, help='一个或多个插件源目录')
    parser.add_argument('-o', '--output', type=Path, help='输出目录')
    parser.add_argument('--store', action='store_true', help='不压缩文件')
    args = parser.parse_args()
    outputs = {}
    try:
        for source in args.sources:
            app, blob = build(source, args.store)
            dest = (args.output or source.parent) / (app + '.zip')
            check(dest not in outputs and not dest.is_symlink(), '输出路径重复或为符号链接')
            outputs[dest] = blob
        for dest, blob in outputs.items():
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(blob)
            print(dest, len(blob), 'B')
    except (OSError, ValueError) as e:
        parser.error(str(e))


if __name__ == '__main__':
    main()
