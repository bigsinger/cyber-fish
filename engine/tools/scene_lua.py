"""仅将随仓库提供的 Lua 核心源码放入 PlatformIO 的编译目录。"""
from pathlib import Path
import shutil

SOURCE = Path(__file__).resolve().parents[1] / "third_party/lua"


def prepare(work: Path):
    work = work.resolve()
    target = work / "src/lua"
    if target.is_symlink() or target.resolve() != target:
        raise ValueError(f"Lua 构建目录不能是链接 {target}")
    target.mkdir(parents=True, exist_ok=True)
    for src in SOURCE.iterdir():
        if src.suffix not in (".c", ".h"):
            continue
        dest = target / src.name
        if dest.is_symlink() or dest.resolve() != dest:
            raise ValueError(f"Lua 构建文件不能是链接 {dest}")
        shutil.copyfile(src, dest)
