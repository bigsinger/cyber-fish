"""仅按允许的名称读取随库提交的压缩美术。不会接触备份、密钥或设备。"""
from io import BytesIO
import hashlib
from pathlib import Path
import zipfile

ROOT = Path(__file__).resolve().parents[1] / "art/source"
EXPECTED = {
    "factory-art": "67633f6e918a6c627056d22ba60023cee0b452a103481cc9a82ba1a4f2edd92c",
    "s3-art": "ffedc725ed1a3c6f27e52358795b4f917ceda8c25891e6d56d99cf554544b05d",
}


def read(name, paths):
    blob = (ROOT / (name + ".zip")).read_bytes()
    if hashlib.sha256(blob).hexdigest() != EXPECTED[name]:
        raise ValueError("素材摘要不匹配 " + name)
    with zipfile.ZipFile(BytesIO(blob)) as z:
        return {p: z.read(p) for p in paths}


def pixel_art():
    stock = read("factory-art", ["pets/pixel.png"] + [f"themes/p{i}.png" for i in range(9)])
    return stock, read("s3-art", ["web/pets2.png"])["web/pets2.png"]


def s3_art():
    data = read("s3-art", ["src/petdata.h", "art/themes.bin"] + [f"web/pets{i}.png" for i in range(4)])
    stock = read("factory-art", [f"themes/{k}{i}.{ext}" for k,ext in (("p","png"),("r","webp")) for i in range(9)])
    data.update({"web/"+k:v for k,v in stock.items()})
    return {Path(k):v for k,v in data.items()}
