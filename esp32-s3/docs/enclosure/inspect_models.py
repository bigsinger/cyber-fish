"""只读核对本地外壳资料。标准库实现，不解包到磁盘，不输出网格、缩略图或设备凭据。"""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import struct
import xml.etree.ElementTree as ET
from zipfile import ZipFile


def bounds(points):
    """各轴最小值、最大值、跨度，保持模型原坐标系。"""
    return [(min(a), max(a), max(a) - min(a)) for a in zip(*points)]


def dimensions(box):
    return " × ".join(f"{d:.3f}" for _, _, d in box)


def read_stl(path):
    # 二进制 STL 的前 80 字节是任意标题。以面数和记录长度判别格式。
    face = struct.Struct("<12fH")
    with path.open("rb") as fp:
        fp.seek(80)
        count, = struct.unpack("<I", fp.read(4))
        if not count or path.stat().st_size != 84 + face.size * count:
            raise ValueError(f"{path.name} 的二进制 STL 长度异常")
        for _ in range(count):
            row = face.unpack(fp.read(face.size))
            yield row[3:6], row[6:9], row[9:12]


def hits(triangles, axis, a, b):
    """沿指定轴作直线。在另两轴的投影三角形内用重心坐标求交。"""
    result = set()
    for tri in triangles:
        (x, y, z), (p, q, r) = [v for i, v in enumerate(zip(*tri)) if i != axis]
        det = (q - r) * (x - z) + (z - y) * (p - r)
        if abs(det) < 1e-10:
            continue
        u = ((q - r) * (a - z) + (z - y) * (b - r)) / det
        v = ((r - p) * (a - z) + (x - z) * (b - r)) / det
        weights = (u, v, 1 - u - v)
        if min(weights) >= -1e-8:
            at = sum(w * point[axis] for w, point in zip(weights, tri))
            result.add(round(at, 5))
    return sorted(result)


# 这些是取样线的位置，单位同模型；尺寸由实际交点给出。
# X 线指定 (Y,Z)，Y 线指定 (X,Z)，Z 线指定 (X,Y)。避开棱边和顶点。
SAMPLES = {
    "前盖20261130": [
        ("前窗", "X", 18.21, 11.8), ("前窗", "Y", 17.23, 11.8),
        ("窗沿", "Z", 10.1, 4.1),
        ("入口", "X", 18.21, 7.8), ("入口", "Y", 17.23, 7.8),
        ("内台阶", "X", 18.21, 9.5), ("内台阶", "Y", 17.23, 9.5),
    ],
    "主体 20261130": [
        ("后孔", "X", 6.44, .8), ("后孔", "Y", 17.23, .8), ("后壁", "Z", 8.17, 27.03),
        ("主腔", "X", 18.21, 20.1), ("主腔", "Y", 17.23, 20.1),
        ("局部凸起", "X", 5.51, 20.1), ("局部凸起", "X", 10.49, 20.1),
        ("台阶根部", "X", 18.21, 35.9), ("台阶根部", "Y", 17.23, 35.9),
        ("台阶前端", "X", 18.21, 37.1), ("台阶前端", "Y", 17.23, 37.1),
    ],
    "FM 鱼缸基座主体11": [
        ("浅槽", "X", 8.21, 2.8), ("浅槽", "Z", 10.15, 8.21), ("浅槽底", "Y", 10.15, 14.24),
        ("深槽上部", "X", 6.15, 3.91), ("深槽上部", "Z", 56.2, 6.2),
        ("深槽台阶", "Y", 55.17, 3.91), ("深槽下部", "X", 2.35, 20.5),
        ("深槽下部", "Z", 56.2, 2.35), ("深槽底", "Y", 55.17, 20.5),
        ("端部缺口", "Z", 77.95, 6.2), ("端部底", "Y", 77.95, 20.5),
    ],
    "鱼缸盖子": [("盖板", "Y", 8.81, 7.13), ("侧沿", "Y", 8.81, .6), ("两沿", "Z", 8.81, 2.3)],
    "棱镜小电视外壳主体": [("局部厚度", "Z", 17.2, 60.01)],
}


def inspect_stl(path):
    tris = list(read_stl(path))
    points = {point for tri in tris for point in tri}
    box = bounds(points)
    print(f"  {len(tris)} 面，{len(points)} 个不同顶点，XYZ 跨度 {dimensions(box)}")
    if path.parent.name == "小方外壳":
        print("  Z 层位", ", ".join(f"{v:.3f}" for v in sorted({p[2] for p in points})))
    for key, samples in SAMPLES.items():
        if key not in path.stem:
            continue
        for label, axis, a, b in samples:
            cuts = hits(tris, "XYZ".index(axis), a, b)
            result = ", ".join(f"{v:.4f}" for v in cuts)
            if len(cuts) == 4:
                result += f"  中段 {cuts[2]-cuts[1]:.4f}，总跨 {cuts[3]-cuts[0]:.4f}"
            elif len(cuts) == 2:
                result += f"  跨度 {cuts[1]-cuts[0]:.4f}"
            print(f"  {label} {axis}({a}, {b})  {result}")


def inspect_project(path, previous):
    # 只读 Bambu Studio 工程的指定字段。对象副本可共享一个网格。
    with ZipFile(path) as archive:
        entries = ("3D/3dmodel.model", "Metadata/model_settings.config",
                   "Metadata/project_settings.config")
        raw = tuple(archive.read(name) for name in entries)
        build, settings = (ET.fromstring(data) for data in raw[:2])
        cfg = json.loads(raw[2])
        items = build.findall("./{*}build/{*}item")
        enabled = sum(x.get("printable", "1") in ("1", "true") for x in items)
        plates = settings.findall("./plate")
        copies = sum(len(x.findall("./model_instance")) for x in plates)
        print(f"  {build.get('unit')}，{len(plates)} 盘，实例 {copies}，可打印 {enabled}/{len(items)}")
        plate_data = json.loads(archive.read("Metadata/plate_1.json"))
        print(f"  第一盘轮廓数 {len(plate_data['bbox_objects'])}")
        names = Counter()
        for obj in settings.findall("./object/metadata[@key='name']"):
            leaf = re.split(r"[\\/]", obj.get("value", ""))[-1]
            names[re.sub(r"(?i)(\.stl)\s+\d+$", r"\1", leaf)] += 1
        for name, count in names.items():
            print(f"  {name} × {count}")
        for key in ("printer_model", "nozzle_diameter", "filament_type", "filament_settings_id",
                    "layer_height", "initial_layer_print_height", "print_settings_id",
                    "wall_loops", "sparse_infill_density", "enable_support", "curr_bed_type", "brim_type"):
            value = cfg.get(key, "未记录")
            print(f"  {key} = {', '.join(map(str, value)) if isinstance(value, list) else value}")
        for entry in archive.namelist():
            if not entry.startswith("3D/Objects/") or not entry.endswith(".model"):
                continue
            part = ET.fromstring(archive.read(entry))
            for mesh in part.findall(".//{*}mesh"):
                points = [tuple(float(v.get(axis)) for axis in "xyz")
                          for v in mesh.findall(".//{*}vertex")]
                faces = len(mesh.findall(".//{*}triangle"))
                print(f"  源网格 {faces} 面，XYZ 跨度 {dimensions(bounds(points))}")
        has_code = any(n.lower().endswith(".gcode") for n in archive.namelist())
        print("  含 .gcode" if has_code else "  无 .gcode")
        if raw in previous:
            print(f"  主模型清单、模型设置和工程设置与「{previous[raw]}」逐字节相同")
        else:
            previous[raw] = path.name


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("directory", type=Path, help="本地外壳资料目录")
    folder = cli.parse_args().directory
    if not folder.is_dir():
        cli.error("请指定现有的本地外壳资料目录")
    previous, counts = {}, Counter()
    for path in sorted(folder.rglob("*")):
        kind = path.suffix.lower()
        if kind not in (".stl", ".3mf", ".sldprt", ".mp4") or not path.is_file():
            continue
        counts[kind] += 1
        print(path.relative_to(folder).as_posix())
        if kind == ".stl":
            inspect_stl(path)
        elif kind == ".3mf":
            inspect_project(path, previous)
    print("共", "，".join(f"{n} 个 {key}" for key, n in sorted(counts.items())))


if __name__ == "__main__":
    main()
