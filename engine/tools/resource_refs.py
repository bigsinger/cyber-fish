"""把公共资源和包内附件的逻辑名称编译成有界的 REF1 引用表。"""
import json
import re
from struct import Struct

HEADER = Struct("<4sHHB")
LOCAL = {"theme/effect.wav": 1, "theme/element.rgbz": 2}


def validate(data, files):
    """校验解包后复用的 refs.bin 以及实际将写入 ZIP 的附件。"""
    if not HEADER.size <= len(data) <= HEADER.size + 9 * 3 or (len(data) - HEADER.size) % 3:
        raise ValueError("refs.bin 长度错误，最多摆放 9 件公共点缀")
    tag, notes, audio, local = HEADER.unpack_from(data)
    props = data[HEADER.size:]
    if tag != b"REF1" or notes & 1 or audio >> 11 or local > 3 or not (notes or audio or local or props):
        raise ValueError("无效或空的 REF1 引用表")
    for name, flag in LOCAL.items():
        if local & flag and not files.get(name.split("/")[1]):
            raise ValueError(f"{name} 引用的包内附件不存在")
    if len(set(props[::3])) != len(props) // 3:
        raise ValueError("同一公共点缀不能摆放多次")
    for k, x, y in zip(props[::3], props[1::3], props[2::3]):
        if k in (30, 31) or k >= 44 or x >= 240 or y >= 240:
            raise ValueError("公共点缀编号或坐标无效")
    return data


def encode(refs, files):
    if not isinstance(refs, list) or not 1 <= len(refs) <= 15 + 11 + 2 + 9:
        raise ValueError("resources.json 应为非空引用数组，最多 37 项")
    notes = audio = local = 0
    seen = set()
    props = bytearray()
    for item in refs:
        key = item.get("ref") if isinstance(item, dict) else item
        if type(key) is not str or key in seen:
            raise ValueError(f"资源引用无效或重复 {key!r}")
        seen.add(key)
        if key in LOCAL and key == item:
            local |= LOCAL[key]
            continue
        match = re.fullmatch(r"public/(notes|audio|decor)/(0|[1-9][0-9]?)", key)
        if not match:
            raise ValueError(f"不支持的资源引用 {key!r}")
        kind, number = match.groups()
        n = int(number)
        if kind == "notes" and key == item and 1 <= n < 16:
            notes |= 1 << n
        elif kind == "audio" and key == item and n < 11:
            audio |= 1 << n
        elif (kind == "decor" and isinstance(item, dict) and set(item) == {"ref", "x", "y"}
              and all(type(item[c]) is int and 0 <= item[c] < 240 for c in ("x", "y"))):
            props.extend((n, item["x"], item["y"]))
        else:
            raise ValueError(f"请核对内置资源编号和点缀坐标 {item!r}")
    return validate(HEADER.pack(b"REF1", notes, audio, local) + bytes(props), files)


def attach(folder, files):
    source, binary = folder / "resources.json", folder / "refs.bin"
    if source.is_file():
        files["refs.bin"] = encode(json.loads(source.read_text(encoding="utf8")), files)
    elif binary.is_file():
        files["refs.bin"] = validate(binary.read_bytes(), files)
