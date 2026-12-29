"""从离线资料生成 GitHub Pages。只写入新目录，不改动固件使用的源文件。"""

import argparse
import re
from pathlib import Path
from shutil import copyfile

HERE = Path(__file__).resolve().parent
DOCS = HERE.parents[1] / "docs"
DEMO = DOCS / "prototype"


def edit(source, target, changes):
    text = source.read_text(encoding="utf-8")
    for old, new in changes:
        if text.count(old) != 1:
            raise ValueError(f"{source.name} 中找不到唯一的 {old!r}，请核对在线版文案")
        text = text.replace(old, new)
    target.write_bytes(text.encode("utf-8"))


def build(site):
    site.mkdir(parents=True, exist_ok=False)
    guide, demo = site / "guide", site / "demo"
    guide.mkdir()
    (site/"c3").mkdir()
    # 保留旧的 /c3/ 书签。使用说明只在同一份 HTML 中维护。
    (site/"c3/index.html").write_bytes((
        '<!doctype html><html lang="zh-CN"><meta charset="utf-8"><title>4 MiB 硬件适配</title>'
        '<meta http-equiv="refresh" content="0;url=../guide/#portable">'
        '<a href="../guide/#portable">ESP32-C3 和 ESP8266 适配说明</a></html>'
    ).encode())
    demo.mkdir()
    copyfile(HERE / "index.html.in", site / "index.html")
    for name in ("ascii.webp", "neon.webp"):
        copyfile(DOCS / "images" / name, site / name)

    edit(DOCS / "赛博鱼缸使用说明.html", guide / "index.html", [
        ("</style>", """
.intro .try{display:inline-block;padding:8px 16px;margin:12px 9px 0 0;border-radius:9px;
  background:var(--aqua);color:var(--night);font-weight:bold;text-decoration:none}
.intro .try:hover{text-decoration:underline}
@media print{.online{display:none}}
</style>"""),
        ('固定场景</a>。</p>', '''固定场景</a>。</p>
<p class="online"><a class="try" href="../demo/">在线试玩 →</a>无需开发板，进度留在浏览器。</p>'''),
        ("打开控制台&nbsp;", "打开实机控制台&nbsp;"),
        ("当前 HTML 文件可离线阅读。", "本页是实机使用说明。"),
        ("项目里的“离线试玩”只操作模拟画面。", '<a href="../demo/">在线试玩</a>只操作模拟画面。'),
        ("ESP32-S3 离线说明", "ESP32-S3 使用说明"),
    ])

    edit(DEMO / "index.html", demo / "index.html", [
        ("多玩法控制台原型", "在线试玩"),
        ("本地原型", "在线试玩"),
        ("url(/pond-atlas.webp?v=10)", "none"),
        ("原型数据仅保存在当前浏览器。", "试玩进度仅保存在当前浏览器。"),
        ("打开玩法说明 ↗</a>", '''试玩操作指南 ↗</a>
<a href="../guide/" target="_blank" rel="noopener">实机使用说明 ↗</a>'''),
        ("网络与访问码由所有玩法共用", "在线试玩 · 以下为模拟设置，不连接开发板"),
    ])
    edit(DEMO / "使用说明.html", demo / "使用说明.html", [
        ("本地原型使用说明", "试玩操作指南"),
        ("<h1>赛博盒子使用说明</h1>", "<h1>赛博盒子试玩指南</h1>"),
        ("本地控制台", "在线试玩"),
        ("这是本地离线原型。保留整个原型目录，用浏览器打开 index.html 即可试玩。", "这是浏览器中的模拟控制台。"),
        ("请用同一浏览器打开原位置的 index.html。", "再次试玩时，请用同一浏览器打开本站。"),
        ("本页可离线阅读。打开上述参考资料需要联网。", '已有开发板？查看<a href="../guide/">实机使用说明</a>。'),
    ])

    # 仅发布控制台实际引用的同目录脚本、样式。绝不递归复制源码树。
    html = (demo / "index.html").read_text(encoding="utf-8")
    assets = re.findall(r'<(?:script src|link rel="stylesheet" href)="([^"]+)"', html)
    if not {"common.js", "controls.js", "prototype.css"}.issubset(assets):
        raise ValueError("请核对控制台脚本和样式引用")
    for name in assets:
        if not re.fullmatch(r"[a-zA-Z0-9_-]+\.(js|css)", name) or (DEMO / name).is_symlink():
            raise ValueError(f"不支持的控制台资源路径 {name!r}")
        if name == "controls.js":
            edit(DEMO / name, demo / name, [
                ("本地原型", "在线试玩"), ("C3 原型", "C3 试玩"), ("8266 原型", "8266 试玩"),
            ])
        elif name == "common.js":
            edit(DEMO / name, demo / name, [("多玩法控制台原型", "在线试玩")])
        else:
            copyfile(DEMO / name, demo / name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="新建的站点输出目录")
    build(parser.parse_args().output)
