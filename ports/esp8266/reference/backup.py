"""本机备份工具，只处理文件，不连接串口。默认验证，不输出镜像或密钥。"""
import argparse
import hashlib
import os
from pathlib import Path

from cryptography.exceptions import InvalidTag
from cryptography.hazmat.primitives.ciphers.aead import AESGCM

ROOT = Path(__file__).resolve().parent
PRIVATE = ROOT / "private"
ARCHIVE = ROOT / "archive" / "aquarium-esp8266ex-4m.gcm"
KEY = PRIVATE / "restore.key"
FULL = PRIVATE / "esp8266ex-full-4m.bin"
APP_SIZE = 943376
FS_START, FS_SIZE = 0x100000, 0x2FA000
FINGERPRINT = "eca59e20a8f544e2982d72f027664bd15d423b88850e71b328851dc51336f3ee"
APP_HASH = "551b02e9593bd3af6de438cdd037e8e90d03c2b67fa84af8cd283a666e77139a"
FS_HASH = "f04f86666249e0c5a3c5d6e37f3749a9f08857abd2695da808e2d67e86e2164d"
HEADER = b"CYBER-FISH-ESP8266EX-4M-v1\n"


def digest(data):
    return hashlib.sha256(data).hexdigest()


def validate(data):
    if len(data) != 4194304 or digest(data) != FINGERPRINT:
        raise ValueError("整片备份的长度或摘要不符")
    if digest(data[:APP_SIZE]) != APP_HASH or data[FS_START+8:FS_START+16] != b"littlefs":
        raise ValueError("固件版本或文件系统位置不匹配")


def save(path, data):
    if path.exists():
        if not path.is_file() or path.read_bytes() != data:
            raise ValueError(f"已有不同内容，拒绝覆盖 {path}")
        return
    path.parent.mkdir(exist_ok=True, parents=True)
    with path.open("xb") as f:
        f.write(data)


def seal():
    if KEY.exists() or ARCHIVE.exists():
        raise ValueError("密钥或密文已存在，拒绝覆盖")
    data = FULL.read_bytes()
    validate(data)
    key = AESGCM.generate_key(bit_length=256)
    nonce = os.urandom(12)
    encrypted = AESGCM(key).encrypt(nonce, data, HEADER)
    save(KEY, key)
    save(ARCHIVE, HEADER + nonce + encrypted)


def recover(key_path, archive):
    packed = archive.read_bytes()
    if not packed.startswith(HEADER) or len(packed) != len(HEADER) + 12 + 4194304 + 16:
        raise ValueError("备份文件版本或长度不正确")
    offset = len(HEADER)
    key = key_path.read_bytes()
    if len(key) != 32:
        raise ValueError("恢复密钥文件应为 32 字节")
    data = AESGCM(key).decrypt(packed[offset:offset+12], packed[offset+12:], HEADER)
    validate(data)
    return data


def rebuild(data):
    """只在 RAM 中使用已验证的 22 个公开界面资源重建空白文件系统。"""
    from littlefs import LittleFS, UserContext

    names = sorted(f"fish-ui-{i}" for i in (*range(10), *range(22, 34)))
    expected = "479ad6d8b1cadaca8fbc9472588b6d5cfb077f78b3ab8b7e1180542a83757e75"

    def filesystem(buffer):
        return LittleFS(context=UserContext(buffer=buffer), block_size=8192, block_count=381,
                        name_max=32, mount=False, disk_version=0x00020000)

    def read_images(fs, clean):
        fs.mount()
        files = {}
        try:
            if clean and sorted(fs.listdir("/")) != names:
                raise ValueError("资源白名单不匹配")
            for name in names:
                with fs.open("/" + name, "rb") as source:
                    files[name] = source.read()
        finally:
            fs.unmount()
        if digest(b"".join(hashlib.sha256(files[name]).digest() for name in names)) != expected:
            raise ValueError("实机资料与原厂 22 份资源不一致，停止重建")
        return files

    files = read_images(filesystem(bytearray(data[FS_START:FS_START + FS_SIZE])), False)
    blank = bytearray([255]) * FS_SIZE
    target = filesystem(blank)
    target.format()
    target.mount()
    try:
        for name in names:
            with target.open("/" + name, "wb") as out:
                out.write(files[name])
    finally:
        target.unmount()
    read_images(filesystem(blank), True)
    return bytes(blank)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--key", type=Path, default=KEY, help="本机私钥文件")
    parser.add_argument("--archive", type=Path, default=ARCHIVE, help="加密的整片镜像")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--extract", action="store_true", help="在 private 下恢复原板整片备份")
    group.add_argument("--kit", type=Path, help="传入原厂中文普通版 littlefs.bin，导出同款空白板所需的两个文件")
    group.add_argument("--rebuild", action="store_true", help="没有原厂资源包时，从备份中提取 22 份资源重建空白板文件系统")
    group.add_argument("--seal", action="store_true", help="首次归档，已有备份时拒绝覆盖")
    args = parser.parse_args()
    if args.seal:
        if args.archive != ARCHIVE or args.key != KEY:
            raise ValueError("首次归档仅支持默认路径")
        seal()
    data = recover(args.key, args.archive)
    if args.extract:
        save(FULL, data)
        print(f"仅供原板恢复 {FULL}")
    elif args.rebuild:
        fs = rebuild(data)
        folder = PRIVATE / "rebuilt-esp8266ex"
        save(folder / "app-0x000000.bin", data[:APP_SIZE])
        save(folder / "littlefs-0x100000.bin", fs)
        print(f"已重建并核对 22 份资源。目录 {folder}。未验证实体空白板。")
    elif args.kit:
        fs = args.kit.read_bytes()
        if len(fs) != FS_SIZE or digest(fs) != FS_HASH:
            raise ValueError("原厂资源不匹配，需要配套的中文普通版 aquarium/littlefs.bin")
        folder = PRIVATE / "clean-esp8266ex"
        save(folder / "app-0x000000.bin", data[:APP_SIZE])
        save(folder / "littlefs-0x100000.bin", fs)
        print(f"同款 4 MiB ESP8266EX 的干净安装文件位于 {folder}")
    print("备份验证通过，4,194,304 字节。未连接或写入设备。")


if __name__ == "__main__":
    try:
        main()
    except InvalidTag:
        raise SystemExit("密钥不匹配或文件被改动，未导出。")
    except (OSError, ValueError) as exc:
        raise SystemExit(str(exc))
