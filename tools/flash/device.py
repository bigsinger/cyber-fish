"""小智 S3 烧录后端。调用方必须在用户选定设备并确认重启后才调用 flash。"""

import hashlib
import io
import json
import os
import re
import struct
import sys
import threading
from contextlib import contextmanager, nullcontext, redirect_stdout
from dataclasses import dataclass
from datetime import datetime
from pathlib import Path
from types import SimpleNamespace
from typing import Callable, List, Optional

from firmware import _partitions

# 打包、控制台升级和换机共享一套插件目录及验签规则。
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "engine" / "tools"))
import servicebank
import plugcatalog
import module_upgrade
from timing import operation


@dataclass(frozen=True)
class Device:
    port: str
    description: str
    serial: str
    vid: Optional[int]
    pid: Optional[int]


_SIZE = 0x1000000
_APP, _RESOURCES = 0x10000, 0x400000
_LIMITS = {
    0: 0x8000, 0x8000: 0x9000, _APP: _RESOURCES, _RESOURCES: 0x800000,
    0x800000: 0x860000, 0x860000: 0xA00000, 0xB00000: 0xBA0000, 0xBA0000: 0xD00000,
}
_BUSY = threading.Lock()


def list_devices() -> List[Device]:
    """仅查询系统串口清单，不探测串口、不复位。"""
    from serial.tools.list_ports import comports
    return [Device(p.device, p.description or "", p.serial_number or "", p.vid, p.pid)
            for p in comports()]


def _require(condition, message):
    if not condition:
        raise RuntimeError(message)


def _serial(value):
    value = value.strip().upper()
    if re.fullmatch(r"(?:[0-9A-F]{2}[:-]?){5}[0-9A-F]{2}", value):
        return value.replace(":", "").replace("-", "")
    return value


def _guard(device):
    serial = _serial(device.serial)
    _require(device.port and serial and serial not in ("N/A", "UNKNOWN", "NONE"),
             "设备缺少 USB 序列号，请改用带唯一序列号的原生 USB 口。")
    ports = list_devices()
    _require([p for p in ports if p.port == device.port] == [device],
             "选中的串口已变化或已拔出，请刷新后重新选择。")
    _require(sum(_serial(p.serial) == serial for p in ports) == 1,
             "USB 序列号重复，无法唯一确认设备。")


def _check_chip(esp, device):
    _require(esp.CHIP_NAME == "ESP32-S3", "芯片不是 ESP32-S3，已停止。")
    _require(not esp.secure_download_mode and not esp.get_secure_boot_enabled()
             and not esp.get_flash_encryption_enabled(),
             "设备启用了安全下载、安全启动或闪存加密，无法安全读写。")
    # esptool 4.14，S3 eFuse 容量编码 1 表示内封 8 MiB。
    _require(esp.get_psram_cap() == 1,
             "未确认 8 MiB 内封 PSRAM。请核对 N16R8 型号，屏幕与喇叭接线须另行确认。")
    mac = bytes(esp.read_mac("BASE_MAC"))
    _require(len(mac) == 6 and mac not in (bytes(6), b"\xff" * 6) and not mac[0] & 1,
             "无法读取有效芯片 MAC。")
    serial = _serial(device.serial)
    if re.fullmatch("[0-9A-F]{12}", serial):
        _require(mac.hex().upper() == serial, "芯片 MAC 与选定的 USB 序列号不符。")
    return mac.hex(":").upper()


def _dependencies():
    import esptool
    import serial
    from esptool.reset import HardReset
    _require(esptool.__version__.startswith("4.14."), "请安装 esptool 4.14.x。")
    return esptool, serial, HardReset


@contextmanager
def _connection(device, log):
    tool, serial, reset = _dependencies()

    class SelectedPort(serial.Serial):
        # 禁止 esptool 在传输中掉线后自行重开同名端口。
        opened_once = False

        def open(self):
            _require(not self.opened_once, "串口已断开，请重新选择设备。")
            _guard(device)
            self.opened_once = True
            super().open()

    port = SelectedPort(port=None, baudrate=115200, exclusive=True)
    port.port = device.port
    port.rts = port.dtr = False
    esp = None
    try:
        port.open()
        _guard(device)
        esp = tool.detect_chip(port=port, baud=115200)
        mac = _check_chip(esp, device)
        esp = esp.run_stub()
        esp.WRITE_FLASH_ATTEMPTS = 1
        esp.change_baud(921600)
        # esptool 的数据流读取沿用端口默认值。USB 停止送数时须能退出，
        # 避免备份和回读永久等待。此处限制一次读取等待，不限制整片操作时长。
        port.timeout = 8
        _require(tool.cmds.detect_flash_size(esp) == "16MB", "需要 16 MiB 闪存。")
        esp.flash_set_parameters(_SIZE)
        log("已确认 ESP32-S3、16 MiB 闪存、8 MiB PSRAM。")
        yield tool, esp, mac
    finally:
        failed = sys.exc_info()[0] is not None
        try:
            if port.is_open:
                if esp is not None:
                    esp.hard_reset()
                else:
                    reset(port).reset()
        except Exception as exc:
            log("自动重启未成功，请重新插拔设备。")
            if not failed:
                raise RuntimeError("校验已结束，自动重启失败，请重新插拔设备。") from exc
        finally:
            port.close()


def _image(raw, label, exact=True):
    # 只识别真实的 ESP 镜像长度，不能把旧版残留在应用区尾部的标识算进去。
    error = label + "不是完整的 ESP32-S3 镜像或摘要不符。"
    _require(len(raw) >= 24 and raw[0] == 0xE9 and 1 <= raw[1] <= 16
             and raw[12:14] == b"\x09\x00" and raw[23] == 1, error)
    end = 24
    for _ in range(raw[1]):
        _require(end + 8 <= len(raw), error)
        end += 8 + struct.unpack_from("<I", raw, end + 4)[0]
    end = (end + 16) & ~15
    _require(end + 32 <= len(raw) and (not exact or end + 32 == len(raw))
             and hashlib.sha256(raw[:end]).digest() == raw[end:end + 32], error)
    return raw[:end]


def _application(raw, plan, installed=False):
    label = "原应用" if installed else "目标应用"
    image = _image(raw, label, exact=not installed)
    markers = (b"XiaoZhi 1.54 ST7789", b"fishApi", b"luaApi", b"CBR1-" + plan.layout.encode())
    _require(all(tag in image for tag in markers)
             and (b"speaker-v1" in image) == (plan.hardware == "s3-speaker"),
             label + "与所选小智机型、赛博盒子引擎或资源布局不匹配。")


def _validate(plan):
    _require(plan.mode in ("upgrade", "factory") and plan.hardware in ("s3-speaker", "s3-xiaozhi")
             and re.fullmatch("[0-9a-f]{8}", plan.layout), "不支持的烧录方式、硬件或布局。")
    segments = plan.segments
    _require(set(segments) in (set(_LIMITS), set(_LIMITS) - {0xBA0000}), "固件分段地址或数量错误。")
    for start, data in segments.items():
        _require(type(start) is int and isinstance(data, bytes) and 0 < len(data) <= _LIMITS[start] - start,
                 "固件分段为空或超出分区。")
    _image(segments[0], "引导程序")
    offline = servicebank.offline(segments[_APP])
    _require(segments[0x8000] == _partitions(offline), "不符合小智 S3 16 MiB 分区表。")
    _require(not offline or len(segments[_APP]) <= servicebank.MODEL_AT - _APP, "应用与模型区重叠。")
    _application(segments[_APP], plan)
    bank = segments[_RESOURCES]
    if servicebank.build_id(segments[_APP]) is not None:
        _require(len(bank) <= 0x230000, "固定资源与原生服务插件槽位重叠。")
    _require(len(bank) >= 24 and struct.unpack_from("<4sII", bank) == (b"CBR1", 1, int(plan.layout, 16))
             and struct.unpack_from("<I", bank, 20)[0] == len(bank), "固定资源布局或长度错误。")
    _require(segments[0x800000].startswith(b"CFZ2") and segments[0xB00000].startswith(b"CBX1")
             and segments[0x860000].startswith(b"CBP2"), "图集或玩法库格式错误。")


def _can_upgrade(before, plan, log=None):
    target_table = plan.segments[0x8000]
    source_table = before[0x8000:0x8c00]
    split = source_table == _partitions() and target_table == _partitions(True)
    _require(split or source_table == target_table, "分区表不一致，不支持保留降级或未知布局。")
    for start, label in ((0, "引导"), (_RESOURCES, "固定资源"),
                         (0x800000, "鱼缸图集"), (0xB00000, "共享图集")):
        data = plan.segments[start]
        _require(before[start:start + len(data)] == data,
                 label + "不一致，无法保留升级。未写入，不会自动清除。")
    _application(before[_APP:_RESOURCES], plan, installed=True)
    headers = [before[pos:pos+4] for pos in plugcatalog.DIRECTORIES]
    _require(b"CBP2" in headers or b"CBP3" in headers, "未识别赛博盒子玩法库，无法保留升级。")
    if b"CBP3" in headers:
        try:
            _, catalog = plugcatalog.checked(before)
        except ValueError as exc:
            raise RuntimeError("无法保留升级，" + str(exc)) from exc
        _require(plugcatalog.MARKER in plan.segments[_APP],
                 "目标固件无法识别共享插件目录。请使用支持 CBP3 的引擎，不可保留降级。")
        _require(not plugcatalog.has_categories(catalog) or plugcatalog.CLASS_MARKER in plan.segments[_APP],
                 "目标固件无法识别分类目录，不可保留降级。")
        _require(not plugcatalog.has_radio(catalog) or plugcatalog.RADIO_MARKER in plan.segments[_APP],
                 "目标固件无法识别独立电台目录，不可保留降级。")
        _require(not plugcatalog.has_subscription(catalog) or plugcatalog.FEED_MARKER in plan.segments[_APP],
                 "目标固件无法识别电台订阅，清除订阅后才可保留降级。")
    old = _image(before[_APP:_RESOURCES], "原应用", exact=False)
    folder = getattr(plan, "plugins", None) or Path(__file__).resolve().parents[2] / "packages/plugins"
    app = plan.segments[_APP]
    services = servicebank.upgrade_segments(before, old, app, folder)
    if split:
        _require(plan.hardware == 's3-speaker' and servicebank.offline(app)
                 and len(app) <= servicebank.MODEL_AT - _APP, "仅允许离线识别机型分出模型区。")
        # 只切分旧 factory 区。保留表所在扇区的保留字节，绝不移动 NVS 和用户分区。
        services[0x8000] = target_table + before[0x8c00:0x9000]
        if log:
            log("单独划出离线识别模型区，写后校验通过再更新分区表。")
        if 0 in servicebank.snapshot(before, servicebank.build_id(old)) or 0x770000 in services:
            model = servicebank.read_model(Path(folder).parent / 'models')
            services[servicebank.MODEL_AT] = model.ljust((len(model) + 4095) & ~4095, b'\xff')
    elif servicebank.offline(app):
        _require(servicebank.offline(old), '现有分区表与离线语音应用标识不符。')
    if plan.hardware != "s3-speaker":
        return services
    try:
        patches = module_upgrade.plan_bundled_refresh(before, plan.segments[0x860000], app, log)
    except ValueError as exc:
        raise RuntimeError("保留升级未写入，" + str(exc)) from exc
    for pos, data in services.items():
        end = (pos + len(data) + 4095) & ~4095
        _require(not any(pos < a + len(b) and end > a for a, b in patches.items()),
                 "原生插件写入范围与玩法更新重叠，未写入。")
    return {**services, **patches}


def _outside_repo(path):
    for parent in (path, *path.parents):
        _require(not os.path.lexists(str(parent / ".git")) and
                 not ((parent / "HEAD").exists() and (parent / "objects").is_dir()),
                 "备份包含私人数据，请选择 Git 仓库之外的本地目录。")


def _backup_root(path):
    _require(not str(path).startswith(("//", "\\\\")), "请选择本地备份目录。")
    root = Path(path).expanduser().resolve()
    _outside_repo(root)
    root.mkdir(mode=0o700, parents=True, exist_ok=True)
    _outside_repo(root.resolve(strict=True))
    return root


def _verify(esp, start, data):
    _require(esp.flash_md5sum(start, len(data)).lower() == hashlib.md5(data).hexdigest(),
             f"闪存校验不一致，起始地址 0x{start:06X}。")


def _save(path, data):
    with path.open("xb") as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    _require(path.read_bytes() == data, "本地备份回读校验失败。")


def _backup(esp, mac, root, log, progress, *, timer=None, name="整机备份"):
    with operation(name, log, timer) as clock:
        clock.stage(name, _SIZE)
        return _read_backup(esp, mac, root, log, progress, clock)


def _read_backup(esp, mac, root, log, progress, clock):
    now = datetime.now().astimezone()
    directory = root / (now.strftime("%Y%m%d-%H%M%S-%f") + "-" + mac.replace(":", ""))
    directory.mkdir(mode=0o700)
    _outside_repo(directory.resolve(strict=True))
    clock.folders.append(directory)
    log(f"正在读取并核对完整闪存，备份目录 {directory}")
    raw = bytearray()
    block = 1024 * 1024
    for pos in range(0, _SIZE, block):
        data = esp.read_flash(pos, block)
        _require(len(data) == block, "闪存读取不完整。")
        _verify(esp, pos, data)
        raw.extend(data)
        progress(5 + 55 * len(raw) / _SIZE)
    image = directory / "flash-0x000000.bin"
    _save(image, raw)
    info = dict(file=image.name, verified=True, created=now.isoformat(), mac=mac,
                chip="ESP32-S3", bytes=len(raw), sha256=hashlib.sha256(raw).hexdigest())
    _save(directory / "metadata.json", (json.dumps(info, indent=2) + "\n").encode())
    log("16 MiB 全片备份已通过设备端和本地回读核验，请勿公开。")
    return directory, raw


def _write(tool, esp, plan):
    if plan.mode == "factory":
        return _write_segments(tool, esp, plan.segments, True)
    updates = {_APP: plan.segments[_APP], **getattr(plan, "updates", {})}
    # esptool 会按地址排序。必须单独提交备用目录，不能先于新数据页写入。
    table = {0x8000: updates.pop(0x8000)} if 0x8000 in updates else {}
    commit = {p: updates.pop(p) for p in plugcatalog.DIRECTORIES if p in updates}
    _require(len(commit) <= 1, "玩法目录只能写入备用页。")
    _write_segments(tool, esp, updates, False)
    if commit or table:
        for start, data in updates.items():
            _verify(esp, start, data)
        for final in (commit, table):
            if not final:
                continue
            _write_segments(tool, esp, final, False)
            for start, data in final.items():
                _verify(esp, start, data)


def _write_segments(tool, esp, segments, factory):
    files = []
    for address, data in sorted(segments.items()):
        f = io.BytesIO(data)
        f.name = f"segment-0x{address:06x}.bin"
        files.append((address, f))
    args = SimpleNamespace(
        addr_filename=files, flash_size="keep", flash_mode="keep", flash_freq="keep",
        force=False, erase_all=factory, encrypt=False, encrypt_files=None,
        ignore_flash_encryption_efuse_setting=False, compress=True, no_compress=False, no_stub=False,
    )
    tool.cmds.write_flash(esp, args)


def _verify_install(esp, plan, before, progress):
    if plan.mode == "upgrade":
        _verify(esp, _APP, plan.segments[_APP])
        start, expected = _RESOURCES, bytearray(before)
        for offset, data in getattr(plan, "updates", {}).items():
            expected[offset:offset + len(data)] = data
        _verify(esp, 0, expected[:_APP])
        if servicebank.offline(plan.segments[_APP]):
            start = servicebank.MODEL_AT
    else:
        start, expected = 0, bytearray(b"\xff") * _SIZE
        for offset, data in plan.segments.items():
            expected[offset:offset + len(data)] = data
    # 工厂安装连同应为空白的所有空隙逐段核对，升级时覆盖全部非应用区。
    block = 1024 * 1024
    for pos in range(start, _SIZE, block):
        _verify(esp, pos, expected[pos:pos + block])
        progress(85 + 14 * (min(_SIZE, pos + block) - start) / (_SIZE - start))


def flash(device: Device, plan, backup_root: Path, log: Callable[[str], None],
          progress: Callable[[float], None], *, dry_run: bool = False, timer=None) -> Path:
    """只访问调用方已确认的设备。只读演练也会重启，生成并核验完整备份。"""
    with operation("刷机只读演练" if dry_run else "一键刷机", log, timer) as clock:
        clock.stage("连接与设备核对")
        return _flash(device, plan, backup_root, log, progress, dry_run, clock)


def _flash(device, plan, backup_root, log, progress, dry_run, clock):
    _require(_BUSY.acquire(blocking=False), "已有烧录或备份任务，请等待完成。")
    try:
        preinstall = getattr(plan, "preinstall", ())
        plan = SimpleNamespace(mode=plan.mode, hardware=plan.hardware, layout=plan.layout,
                               segments=dict(plan.segments), plugins=getattr(plan, "plugins", None), updates={})
        progress(0)
        _validate(plan)
        if preinstall:
            _require(plan.mode == "factory" and plan.hardware == "s3-speaker", "不支持此预装方式。")
            plan.segments.update(servicebank.preinstall_segments(plan.segments[_APP], plan.plugins, preinstall))
            log(f"已核验 {len(preinstall)} 个配套原生插件，清除安装后自动启动。")
        _guard(device)
        root = _backup_root(backup_root)
        log("只读演练将重启设备并备份，不写入闪存。" if dry_run else "正在进入下载模式，设备会重启。")
        # 无控制台的 Windows GUI 没有 stdout，esptool 4 仍会主动 flush。
        output = redirect_stdout(io.StringIO()) if sys.stdout is None else nullcontext()
        with output, _connection(device, log) as (tool, esp, mac):
            progress(5)
            directory, before = _backup(esp, mac, root, log, progress, timer=clock)
            clock.stage("安装方案核对")
            if plan.mode == "upgrade":
                plan.updates = _can_upgrade(before, plan, log)
                if any(p in plan.updates for p in plugcatalog.DIRECTORIES):
                    log("保留升级核对通过，将先核验应用和新数据，再切换玩法目录。")
                elif plan.updates:
                    log("保留升级核对通过，配套服务插件已验签。写入备用区后由新引擎首次启动时激活。")
                else:
                    log("保留升级核对通过，仅更新应用。")
            else:
                log("已核对清除安装所需的硬件与目标分区。")
            progress(65)
            _guard(device)
            _require(_check_chip(esp, device) == mac, "芯片身份已变化，停止操作。")
            if not dry_run:
                log("正在清空并安装完整固件，请勿断电。" if plan.mode == "factory"
                    else "正在写入应用，请勿断电。")
                size = (sum(map(len, plan.segments.values())) if plan.mode == "factory"
                        else len(plan.segments[_APP]) + sum(map(len, plan.updates.values())))
                clock.stage("清除并写入" if plan.mode == "factory" else
                            "写入应用和配套内容" if plan.updates else "写入应用", size)
                _write(tool, esp, plan)
                clock.stage("写后校验")
                progress(85)
                log("正在核验写入结果及其余分区。")
                _verify_install(esp, plan, before, progress)
            clock.stage("设备重启")
        log("只读演练通过，未写入闪存，已重启。" if dry_run else "写入和校验完成，已重启。")
        progress(100)
        return directory
    except RuntimeError:
        raise
    except Exception as exc:
        raise RuntimeError(f"操作失败，请检查设备连接、备份目录与错误信息。{exc}") from exc
    finally:
        _BUSY.release()
