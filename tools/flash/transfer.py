"""两台小智 S3 之间迁移。源机只读，目标机只改动内容不同的扇区。"""
import io
import struct
from contextlib import redirect_stdout
from pathlib import Path
from types import SimpleNamespace

import device as hw
import firmware as fw
from timing import operation

PAGE = 4096
SIZE = 16 * 1024 * 1024
NVS = slice(0x9000, 0xF000)
PART = slice(0x8000, 0x8C00)


def _u32(data, pos):
    return struct.unpack_from("<I", data, pos)[0]


def _fixed_parts(raw):
    hw._require(len(raw) == SIZE and raw[PART] in (hw._partitions(), hw._partitions(True)),
                "A 不是受支持的小智 S3 赛博盒子，不能作为换机来源。")
    boot = hw._image(raw[:0x8000], "A 的引导程序", exact=False)
    app = hw._image(raw[0x10000:0x400000], "A 的应用", exact=False)
    speaker = b"speaker-v1" in app
    parts = {0x10000: app}
    for start, offset, add, stop in ((0x400000, 20, 0, 0x800000),
                                    (0x800000, 4, 16, 0x860000),
                                    (0xB00000, 4, 0, 0xBA0000)):
        n = _u32(raw, start + offset) + add
        hw._require(16 < n <= stop-start, "A 的固定资源目录无效。")
        parts[start] = raw[start:start+n]
    layout = fw._resources(parts, speaker)
    hardware = "s3-speaker" if speaker else "s3-xiaozhi"
    hw._application(raw[0x10000:0x400000], SimpleNamespace(layout=layout, hardware=hardware), installed=True)
    try:
        _, catalog = hw.plugcatalog.checked(raw)
    except ValueError as exc:
        raise RuntimeError("A 的玩法库不可迁移，" + str(exc)) from exc
    hw._require(catalog[:8] != hw.plugcatalog.SHARED or hw.plugcatalog.MARKER in app,
                "A 的应用与插件目录不兼容，未写入 B。")
    hw._require(not hw.plugcatalog.has_categories(catalog) or hw.plugcatalog.CLASS_MARKER in app,
                "A 的应用与分类目录不兼容，未写入 B。")
    hw._require(not hw.plugcatalog.has_radio(catalog) or hw.plugcatalog.RADIO_MARKER in app,
                "A 的应用与电台目录不兼容，未写入 B。")
    hw._require(not hw.plugcatalog.has_subscription(catalog) or hw.plugcatalog.FEED_MARKER in app,
                "A 的应用与电台订阅不兼容，未写入 B。")
    # _image 返回摘要之前的有效部分。保留随附的 32 字节摘要，
    # 防止旧 ROM 在应用或图集尾部留下的无关数据进入新设备。
    if hw.servicebank.build_id(app) is not None:
        hw._require(len(parts[0x400000]) <= 0x230000, "固定资源与插件槽位重叠。")
        parts.update(hw.servicebank.migration_segments(raw, app))
    sb = hw.servicebank
    hw._require(raw[PART] == hw._partitions(sb.offline(app)), '源机应用与分区布局不匹配。')
    if sb.offline(app):
        hw._require(len(app)+32 <= sb.MODEL_AT-0x10000, '源机模型分区越界。')
        data = raw[sb.MODEL_AT:sb.MODEL_AT+sb.MODEL_BYTES]
        if data[:4] == b'PK\x03\x04':
            parts[sb.MODEL_AT] = sb.validate_model(data)
    parts[0] = raw[:len(boot)+32]
    parts[0x8000] = raw[PART]
    parts[0x10000] = raw[0x10000:0x10000+len(app)+32]
    return hardware, parts


def inspect_source(raw):
    return _fixed_parts(raw)[0]


def build_image(source, before, *, copy_network=True):
    """不克隆设备身份。非赛博盒子目标使用新设置区，不导入旧系统记录。"""
    import nvs_sync
    hw._require(len(before) == SIZE, "B 的备份长度不正确。")
    hardware, fixed = _fixed_parts(source)
    existing = before[PART] in (hw._partitions(), hw._partitions(True))
    # 仅将相同布局的 B 视为可保留其原生 NVS 的目标，避免把旧 OTA 元数据当设置。
    if existing:
        fw_b = hw._image(before[0x10000:0x400000], "B 的应用", exact=False)
        hw._require(b"XiaoZhi 1.54 ST7789" in fw_b and b"CBR1-" in fw_b,
                    "B 的引导布局相同但应用未知，请先核对硬件。")
    old = before[NVS] if existing else b"\xff" * 0x6000
    config = nvs_sync.build(bytes(source[NVS]), bytes(old),
                            copy_network=copy_network, copy_voice=not hw.servicebank.offline(fixed[0x10000]))
    hw._require(len(config) == 0x6000, "设置重组长度异常。")
    image = bytearray(b"\xff") * SIZE
    for start, part in fixed.items():
        image[start:start+len(part)] = part
    # 玩法和插件双目录、离散页、上传素材、留言及音频分区作为整体迁移，包含回滚与存档。
    for start, stop in ((0x860000, 0xA40000), (0xBA0000, SIZE)):
        image[start:stop] = source[start:stop]
    image[NVS] = config
    # 射频参数、未分配空隙不承载玩法数据，绝不从 A 带到 B。
    for start, stop in ((0xF000, 0x10000), (0xA40000, 0xB00000)):
        image[start:stop] = before[start:stop] if existing else b"\xff" * (stop-start)
    # 4.0 的语音/电台备用区跨越原空隙。只复制源机的已验签主镜像和重建目录，
    # 不允许目标机之前的目录指向错误的程序，也不复制源机的废弃镜像。
    dirs = hw.servicebank.DIRECTORIES
    if dirs[0] in fixed or hw.servicebank._read_index(before):
        image[0xA40000:0xAF2000] = b"\xff" * (0xAF2000 - 0xA40000)
    for pos in dirs:
        if pos in fixed:
            image[pos:pos + PAGE] = fixed[pos]
    # 4.2 的最后 14 页专用于日期时间插件。既不复制旧系统残片，也不沿用 B 的提醒。
    sb = hw.servicebank
    if sb.slots_for(fixed[0x10000]) >= 3 or (existing and sb.slots_for(fw_b) >= 3):
        for pos in sb.CALENDAR:
            image[pos:pos + sb.CAL_BYTES] = fixed.get(pos, b'').ljust(sb.CAL_BYTES, b'\xff')
    hw._require(len(image) == SIZE and inspect_source(image) == hardware, "迁移镜像校验失败。")
    return image


def changed_segments(before, image):
    """按扇区比较，合并连续差异。传输块至多 1 MiB，便于反馈进度。"""
    hw._require(len(before) == len(image) == SIZE, "镜像尺寸无效。")
    start = None
    boundaries = (0x8000, 0x9000, 0xF000, 0x10000, 0x860000, 0x862000, 0xAF0000, 0xAF2000, 0xAF9000, 0xB00000, 0xD00000, 0xD02000)
    for pos in range(0, SIZE + PAGE, PAGE):
        changed = pos < SIZE and before[pos:pos+PAGE] != image[pos:pos+PAGE]
        if start is not None and (not changed or pos in boundaries or pos-start >= 1024*1024):
            yield start, bytes(image[start:pos])
            start = None
        if changed and start is None:
            start = pos


def write_target(tool, esp, before, image, log, progress, *, timer=None):
    with operation("目标机差异写入与校验", log, timer) as clock:
        clock.stage("比较扇区")
        _write_target(tool, esp, before, image, log, progress, clock)


def _write_target(tool, esp, before, image, log, progress, clock):
    blocks = list(changed_segments(before, image))
    if blocks:
        size = sum(len(v) for _, v in blocks)
        log(f"仅需更新 {size//1024:,} KiB，占整片闪存的 {size/SIZE:.2%}。正在写入 B，请勿断电。")
        clock.stage("写入 B 差异扇区", size)
    else:
        log("目标内容一致，跳过写入。")
    # 先写数据，最后写目录、设置和启动信息。全空白页由相同的写入过程擦除。
    def order(block):
        pos = block[0]
        if pos < 0x8000:
            return 4
        if pos < 0x9000:
            return 3
        if pos < 0xF000:
            return 2
        if 0x860000 <= pos < 0x862000 or 0xAF0000 <= pos < 0xAF2000 or 0xD00000 <= pos < 0xD02000:
            return 1
        return 0

    blocks.sort(key=order)
    for i, (pos, data) in enumerate(blocks):
        f = io.BytesIO(data)
        f.name = f"block-0x{pos:06x}.bin"
        args = SimpleNamespace(addr_filename=[(pos, f)], flash_size="keep", flash_mode="keep",
                               flash_freq="keep", force=False, erase_all=False, encrypt=False,
                               encrypt_files=None, ignore_flash_encryption_efuse_setting=False,
                               compress=True, no_compress=False, no_stub=False)
        tool.cmds.write_flash(esp, args)
        progress(69 + 19 * (i+1) / len(blocks))
    clock.stage("B 全片校验")
    log("正在逐段核对 B 的全部 16 MiB 闪存。")
    for i in range(16):
        pos = i * 1024 * 1024
        hw._verify(esp, pos, image[pos:pos+1024*1024])
        progress(88 + 11 * (i+1) / 16)


def migrate(source, target, backup_root: Path, log, progress, *, copy_network=True, dry_run=False, timer=None):
    with operation("换机只读演练" if dry_run else "一键换机", log, timer) as clock:
        clock.stage("核对设备并连接 A")
        return _migrate(source, target, backup_root, log, progress, copy_network, dry_run, clock)


def _migrate(source, target, backup_root, log, progress, copy_network, dry_run, clock):
    hw._require(source.port != target.port and hw._serial(source.serial) != hw._serial(target.serial),
                "A 和 B 必须选择两台不同的设备。")
    hw._require(hw._BUSY.acquire(blocking=False), "已有任务正在运行。")
    try:
        hw._guard(source)
        hw._guard(target)
        root = hw._backup_root(backup_root)
        progress(0)
        log("读取源机 A。两台设备将分别重启，请保持连接。")
        with redirect_stdout(io.StringIO()), hw._connection(source, log) as (_, esp, mac_a):
            src_dir, raw = hw._backup(esp, mac_a, root, log, lambda p: progress(p*0.54),
                                      timer=clock, name="A 源机备份")
            clock.stage("A 重启与固件核对")
        kind = inspect_source(raw)
        log("已校验 A 的应用、固定资源和玩法库，版本为" +
            ("小智有声版。" if kind == "s3-speaker" else "小智无声版。"))
        clock.stage("连接 B")
        hw._guard(target)
        with redirect_stdout(io.StringIO()), hw._connection(target, log) as (tool, esp, mac_b):
            hw._require(mac_a != mac_b, "A 与 B 的芯片身份相同，拒绝写入。")
            log("备份目标机 B，原数据可从该机的备份找回。")
            dst_dir, before = hw._backup(esp, mac_b, root, log, lambda p: progress(33 + p*0.54),
                                         timer=clock, name="B 目标机备份")
            clock.stage("生成迁移镜像")
            if before[PART] in (hw._partitions(), hw._partitions(True)):
                log("合并设置，保留 B 独立的语音身份与服务配置。")
            else:
                log("B 为其他布局，旧配对不会导入。新系统将使用 B 自己的身份。")
            image = build_image(raw, before, copy_network=copy_network)
            progress(69)
            hw._guard(target)
            hw._require(hw._check_chip(esp, target) == mac_b, "目标机身份发生变化。")
            if not dry_run:
                write_target(tool, esp, before, image, log, progress, timer=clock)
            clock.stage("B 重启")
        log("只读演练完成，两台均未写入。" if dry_run else "换机校验通过，B 已重启。")
        progress(100)
        return src_dir, dst_dir
    except (ValueError, RuntimeError):
        raise
    except Exception as exc:
        raise RuntimeError(f"换机未完成，请检查设备和本地备份。{exc}") from exc
    finally:
        hw._BUSY.release()
