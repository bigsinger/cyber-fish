"""离线模拟原生插件安装、换机和掉电恢复。python -B engine/tests/test_servicebank.py"""
import ctypes as ct
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
import zlib

from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives import hashes, serialization as ser
from cryptography.hazmat.primitives.asymmetric import ec

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'tools'))
import servicebank as sb

CHECK = ct.CFUNCTYPE(ct.c_uint, ct.c_uint, ct.c_void_p, ct.c_uint, ct.c_void_p, ct.c_uint)
BUILD = hashlib.sha256(b'host service test build').digest()
NEW = hashlib.sha256(b'host service test next').digest()
LEGACY_APP = sb.API_MARKER + BUILD
FOUR_APP = LEGACY_APP + sb.LEGACY_MARKER4
OLD_APP = LEGACY_APP + sb.SLOTS_MARKER
NEW_APP = sb.API_MARKER + NEW + sb.SLOTS_MARKER
VOICE = bytes(range(251)) * 3211 + b'a'
RADIO = b'radio' * 3567
CAL = b'calendar' * 8192
PRESENCE = b'presence' * 2901
BLANK = b'\xff' * 0x1000000


def load_cpp(folder, *, wide=False):
    src = HERE / 'checks' / 'servicebank.cpp'
    out = folder / (('bank413' if wide else 'bank') + ('.dll' if os.name == 'nt' else '.so'))
    define = 'CYBERBOX_RADIO_413'
    if os.name == 'nt' and not shutil.which('g++'):
        flag = f'/D{define}' if wide else ''
        cmd = f'cl.exe /nologo /std:c++14 /utf-8 /EHsc /LD /W4 {flag} "{src}" /Fe:{out.name}'
        if not shutil.which('cl.exe'):
            where = Path(os.environ.get('ProgramFiles(x86)', '')) / 'Microsoft Visual Studio/Installer/vswhere.exe'
            if not where.is_file():
                return None
            installation = subprocess.check_output(
                [str(where), '-latest', '-products', '*', '-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
                 '-property', 'installationPath'], text=True).strip()
            if not installation:
                return None
            vs = Path(installation) / 'Common7/Tools/VsDevCmd.bat'
            cmd = f'call "{vs}" -no_logo -arch=x64 && {cmd}'
        subprocess.run('cmd.exe /d /c ' + cmd, check=True, cwd=folder)
    elif shutil.which('g++'):
        flags = [f'-D{define}'] if wide else []
        subprocess.run(['g++', *flags, '-std=c++14', '-fPIC', '-shared', '-Wall', '-Wextra', '-o', str(out), str(src)],
                       check=True, cwd=folder)
    else:
        return None
    return ct.CDLL(str(out))


def apply(raw, segments):
    for address, data in segments.items():
        raw[address:address + len(data)] = data
    return raw


class Services(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.folder = Path(cls.tmp.name)
        cls.cpp = load_cpp(cls.folder)
        wide = cls.folder/'wide'
        wide.mkdir()
        cls.cpp413 = load_cpp(wide, wide=True)
        cls.key = cls.folder / 'temporary.pem'
        key = ec.generate_private_key(ec.SECP256R1())
        cls.key.write_bytes(key.private_bytes(ser.Encoding.PEM, ser.PrivateFormat.PKCS8, ser.NoEncryption()))
        cls.original = sb.PUBLISHER
        sb.PUBLISHER = cls.folder / 'temporary.der'
        public = key.public_key()
        sb.PUBLISHER.write_bytes(public.public_bytes(ser.Encoding.DER, ser.PublicFormat.SubjectPublicKeyInfo))
        cls.voice = sb.make_zip(0, VOICE, BUILD, cls.key)
        cls.radio = sb.make_zip(1, RADIO, BUILD, cls.key)
        cls.calendar = sb.make_zip(2, CAL, BUILD, cls.key, 0x040200)
        # 迁移测试使用历史第四项，当前签发工具只接收三个有效编号。
        old = sb.MANIFEST.pack(b'CVP1', 1, 3, sb.TARGET, 0x040900, len(PRESENCE), BUILD,
                               hashlib.sha256(PRESENCE).digest())
        sig = key.sign(old, ec.ECDSA(hashes.SHA256()))
        cls.presence = sb._zip(old + sb.SIGNATURE.pack(sig, len(sig)), PRESENCE)
        cls.factory = sb.factory_segments({0: cls.voice, 1: cls.radio}, BUILD)

        @CHECK
        def handler(op, p, n, out, length):
            blob = ct.string_at(p, n)
            if op == 0:
                return zlib.crc32(blob, length)
            if op == 1:
                try:
                    public.verify(ct.string_at(out, length), blob, ec.ECDSA(hashes.SHA256()))
                    return 1
                except InvalidSignature:
                    return 0
            ct.memmove(out, hashlib.sha256(blob).digest(), length)
            return 1
        cls.handler = handler

    @classmethod
    def tearDownClass(cls):
        sb.PUBLISHER = cls.original
        if os.name == 'nt' and cls.cpp:
            import _ctypes
            _ctypes.FreeLibrary(cls.cpp._handle)
            if cls.cpp413:
                _ctypes.FreeLibrary(cls.cpp413._handle)
        cls.tmp.cleanup()

    def setUp(self):
        self.raw = bytearray(BLANK)

    def mount(self, build=BUILD):
        if self.cpp is None:
            self.skipTest('缺少主机 C++ 编译器')
        self.assertTrue(self.cpp.start((ct.c_ubyte * len(self.raw)).from_buffer(self.raw), self.handler, build))

    def upload(self, slot, data, delta=0):
        return self.cpp.upload(slot, data, len(data), len(data) + delta)

    def test_python_roundtrip_and_reject(self):
        self.assertEqual(sb.make_zip(0, VOICE, BUILD, self.key), self.voice)
        self.assertEqual(len(self.voice), len(VOICE) + 482)
        self.assertEqual(sb.inspect_zip(self.radio, BUILD)['image'], RADIO)
        for blob in (self.voice[:-1], self.radio + b'x', self.voice.replace(b'manifest.bin', b'manifest.zip')):
            with self.assertRaises(ValueError):
                sb.inspect_zip(blob, BUILD)
        with self.assertRaises(ValueError):
            sb.make_zip(1, bytes(sb.CAPACITY[1] + 1), BUILD, self.key)
        with self.assertRaises(ValueError):
            sb.factory_segments({1: self.voice}, BUILD)
        with self.assertRaises(ValueError):
            sb.inspect_zip(self.radio, NEW)
        apply(self.raw, self.factory)
        self.assertEqual(sb.snapshot(self.raw, BUILD)[0]['image'], VOICE)
        self.raw[sb.ADDRESS[0]] ^= 1
        with self.assertRaises(ValueError):
            sb.snapshot(self.raw, BUILD)

    def test_streaming_upload_across_flash_gap_and_recovery(self):
        self.mount()
        self.assertFalse(self.upload(0, self.voice[:-100], 100))
        self.assertFalse(sb.snapshot(self.raw, BUILD))
        self.assertTrue(self.upload(0, self.voice))
        self.assertEqual(self.cpp.reads(0), 6)
        self.assertFalse(self.upload(0, self.voice))
        self.assertEqual(sb.snapshot(self.raw, BUILD)[0]['image'], VOICE)
        self.cpp.failAfter(147)  # 进入横跨留言区的第二段
        self.assertFalse(self.cpp.applySlot(0))
        self.assertTrue(sb.snapshot(self.raw, BUILD)[0]['pending'])
        self.assertEqual(self.raw[0x800000:0xA40000], BLANK[0x800000:0xA40000])
        self.mount()
        self.assertEqual(self.cpp.reads(0), 3)
        self.assertFalse(sb.snapshot(self.raw, BUILD)[0]['pending'])
        self.assertEqual(self.raw[0x630000:0x630000 + len(VOICE)], VOICE)
        self.assertLess(self.cpp.countWrites(), 60)
        self.mount()
        self.assertEqual(self.cpp.countWrites(), 0)
        self.assertTrue(self.cpp.setAuto(0, 0))
        self.assertTrue(self.upload(0, sb.make_zip(0, b'smaller', BUILD, self.key, 0x040001)))
        self.assertTrue(self.cpp.applySlot(0))
        self.assertEqual(self.cpp.reads(0), 1)
        self.mount(NEW)
        self.assertEqual(self.cpp.reads(0), 0)

    def test_signed_manifest_checked_before_erase_and_bad_trailer_rejected(self):
        self.mount()
        info = sb.inspect_zip(self.radio)
        record = bytearray(info['record'])
        record[84] ^= 8
        invalid = sb._zip(record, RADIO)
        self.assertFalse(self.upload(1, invalid))
        self.assertFalse(self.upload(0, self.radio))
        self.assertFalse(self.upload(1, sb.make_zip(1, RADIO, NEW, self.key)))
        self.assertEqual(self.cpp.countWrites(), 0)
        self.assertFalse(self.upload(1, self.radio[:-1] + b'X'))
        self.assertFalse(self.upload(1, sb._zip(info['record'], b'a' * len(RADIO))))
        self.assertFalse(self.upload(1, self.radio, -1))
        self.assertEqual(sb.snapshot(self.raw, BUILD), {})

    def test_damaged_pending_can_be_replaced_without_uninstall(self):
        self.mount()
        self.assertTrue(self.upload(1, self.radio))
        self.raw[0xAC0000] ^= 1
        self.mount()
        self.assertEqual(self.cpp.reads(1), 6)
        self.assertTrue(self.upload(1, self.radio))
        self.assertTrue(self.cpp.applySlot(1))
        self.assertEqual(self.cpp.reads(1), 3)

    def test_hot_uninstall_and_reinstall_only_changes_directory(self):
        self.mount()
        self.assertTrue(self.upload(1, self.radio))
        self.assertTrue(self.cpp.applySlot(1))
        self.mount()
        self.assertTrue(self.cpp.detachSlot(1))
        self.assertEqual(self.cpp.countWrites(), 1)
        self.assertEqual(sb.snapshot(self.raw, BUILD), {})
        self.mount()
        self.assertEqual(self.cpp.reads(1), 0)
        self.assertTrue(self.upload(1, self.radio))
        self.assertTrue(self.cpp.applySlot(1))
        self.assertEqual(self.cpp.countWrites(), 2)
        self.assertEqual(self.cpp.reads(1), 3)

    def test_remove_and_interrupted_directory(self):
        apply(self.raw, self.factory)
        self.mount()
        self.assertEqual(self.cpp.reads(0), 3)
        self.assertEqual(self.cpp.reads(1), 3)
        self.cpp.failAfter(0)
        self.assertFalse(self.cpp.setAuto(1, 0))
        self.mount()
        self.assertEqual(self.cpp.reads(1), 3)
        self.assertTrue(self.cpp.removeSlot(1, 1))
        self.assertEqual(self.cpp.reads(1), 0)
        self.assertEqual(self.raw[0x740000:0x740000+len(RADIO)], RADIO)
        self.mount()
        self.assertEqual(self.raw[0x740000:0x770000], BLANK[0x740000:0x770000])
        self.assertEqual(self.cpp.countWrites(), (len(RADIO) + 4095) // 4096 + 1)
        self.assertEqual(self.cpp.reads(0), 3)
        self.assertTrue(self.cpp.removeSlot(0, 0))
        self.assertFalse(sb.snapshot(self.raw, BUILD))

    def test_cvd1_wide_radio_on_shadow_survives_transfer(self):
        # 旧电台槽是 192 KiB。历史包即使跨过新日历和感知页，也只能按旧边界迁移。
        audio = RADIO * 10
        old = sb.MANIFEST.pack(b'CVP1', 1, 1, sb.TARGET, 0x040100, len(audio), BUILD,
                               hashlib.sha256(audio).digest())
        signer = ser.load_pem_private_key(self.key.read_bytes(), password=None)
        sig = signer.sign(old, ec.ECDSA(hashes.SHA256()))
        record = old + sb.SIGNATURE.pack(sig, len(sig))
        apply(self.raw, {0xAC0000: audio, 0xAF0000: sb._directory([b'', record], 8, 2, 2)})
        self.assertEqual(sb.snapshot(self.raw, BUILD)[1]['image'], audio)
        rebuilt = apply(bytearray(BLANK), sb.migration_segments(self.raw, LEGACY_APP))
        self.assertEqual(sb.snapshot(rebuilt, BUILD)[1]['image'], audio)
        self.assertEqual(rebuilt[0xAF0000:0xAF0004], b'CVD1')
        with self.assertRaises(ValueError):
            sb.migration_segments(self.raw, OLD_APP)
        with self.assertRaises(ValueError):
            sb.inspect_zip(sb._zip(record, audio), BUILD)

    def test_tts_is_a_separate_abi_and_survives_a_host_update(self):
        import struct
        provider = struct.pack('<5I', 0x31535454, 12000, 15000, 240000, 0x42700040) + b'x'*148000
        blob = sb.make_zip(3, provider, sb.TTS_ABI, self.key)
        apply(self.raw, self.factory)
        self.mount()
        self.assertTrue(self.upload(3, blob))
        self.assertEqual(sb.snapshot(self.raw, BUILD)[3]['image'], provider)
        self.mount()
        self.assertEqual(bytes(self.raw[sb.TTS_ADDRESS:sb.TTS_ADDRESS+len(provider)]), provider)
        app = sb.API_MARKER + BUILD + sb.TTS_MARKER
        moved = apply(bytearray(BLANK), sb.migration_segments(self.raw, app))
        self.assertEqual(sb.snapshot(moved, BUILD)[3]['image'], provider)
        with self.assertRaises(ValueError):
            sb.upgrade_segments(moved, app, NEW_APP, None)
        with tempfile.TemporaryDirectory() as tmp:
            for i, data in enumerate((VOICE, RADIO, CAL)):
                (Path(tmp)/sb.NAMES[i]).write_bytes(sb.make_zip(i, data, NEW, self.key))
            patch = sb.upgrade_segments(moved, app, sb.API_MARKER + NEW + sb.TTS_MARKER, Path(tmp))
            self.assertNotIn(sb.TTS_ADDRESS, patch)
            self.assertNotIn(0xa80000, patch)
            apply(moved, patch)
            self.assertEqual(sb.snapshot(moved, NEW)[3]['image'], provider)
            self.assertFalse(sb.snapshot(moved, NEW)[3]['pending'])

    def test_split_pages_are_independent(self):
        apply(self.raw, self.factory)
        self.mount()
        self.assertTrue(self.upload(2, self.calendar))
        self.assertFalse(self.upload(3, self.presence))
        with self.assertRaises(ValueError):
            sb.make_zip(3, PRESENCE, BUILD, self.key)
        with self.assertRaises(ValueError):
            sb.factory_segments({3: self.presence}, BUILD)
        self.assertFalse(self.upload(4, self.presence))
        self.assertFalse(self.upload(2, self.presence))
        self.assertEqual(set(sb.snapshot(self.raw)), {0, 1, 2})
        self.cpp.failAfter(7)
        self.assertFalse(self.cpp.applySlot(2))
        self.mount()
        for i in range(3):
            self.assertEqual(self.cpp.reads(i), 3)
        self.assertEqual(self.cpp.reads(3), 0)
        self.assertEqual(self.raw[0x750000:0x760000], CAL)
        self.assertEqual(self.raw[0x760000:0x770000], BLANK[0x760000:0x770000])
        self.assertEqual(self.raw[0xAF2000:0xB00000], BLANK[0xAF2000:0xB00000])
        self.assertTrue(self.cpp.removeSlot(1, 0))
        self.assertEqual(sb.snapshot(self.raw)[2]['image'], CAL)
        self.assertTrue(self.cpp.removeSlot(2, 0))
        self.assertFalse(self.cpp.detachSlot(4))
        self.assertEqual(set(sb.snapshot(self.raw)), {0})

    def test_v1_upgrade_keeps_station_and_adds_calendar_once(self):
        base = sb.factory_segments({0: self.voice, 1: self.radio}, BUILD, 2)
        apply(self.raw, base)
        # 来自 4.1，关闭电台自动启动。新固件升级不得重新启动电台。
        _, _, _, _, records = sb._read_index(self.raw)
        apply(self.raw, {sb.DIRECTORIES[0]: sb._directory(records, 3, 1)})
        self.assertEqual(set(sb.snapshot(self.raw, BUILD)), {0, 1})
        self.assertEqual(set(sb.migration_segments(self.raw, LEGACY_APP)), set(base))
        with tempfile.TemporaryDirectory() as d:
            folder = Path(d)
            for i, data in enumerate((VOICE, RADIO, CAL)):
                (folder / sb.NAMES[i]).write_bytes(sb.make_zip(i, data, NEW, self.key))
            updates = sb.upgrade_segments(self.raw, LEGACY_APP, NEW_APP, folder)
            self.assertEqual(set(updates), {0x770000, 0xA40000, 0xAC0000, 0xAD0000, 0xAF1000})
            apply(self.raw, updates)
            self.assertEqual(self.raw[0xAF0000:0xAF0004], b'CVD1')
            self.assertEqual(self.raw[0xAF1000:0xAF1004], b'CVD2')
            pending = sb.snapshot(self.raw, NEW)
            self.assertEqual(set(pending), {0, 1, 2})
            self.assertTrue(all(x['pending'] for x in pending.values()))
            self.assertFalse(pending[1]['autostart'])
            self.assertTrue(pending[2]['autostart'])
            self.mount(NEW)
            self.assertEqual([self.cpp.reads(i) for i in range(4)], [3, 1, 3, 0])
            with self.assertRaises(ValueError):
                sb.upgrade_segments(self.raw, NEW_APP, LEGACY_APP, folder)
            self.assertTrue(self.cpp.detachSlot(2))
            for i, data in enumerate((VOICE, RADIO, CAL)):
                (folder / sb.NAMES[i]).write_bytes(sb.make_zip(i, data, BUILD, self.key))
            apply(self.raw, sb.upgrade_segments(self.raw, NEW_APP, OLD_APP, folder))
            self.mount()
            self.assertEqual([self.cpp.reads(i) for i in range(4)], [3, 1, 0, 0])

    def test_empty_v1_and_three_service_preinstall(self):
        with tempfile.TemporaryDirectory() as d:
            folder = Path(d)
            for i, data in enumerate((self.voice, self.radio, self.calendar)):
                (folder / sb.NAMES[i]).write_bytes(data)
            for raw in (BLANK, apply(bytearray(BLANK), sb.factory_segments({}, BUILD, 2))):
                self.raw = apply(bytearray(raw), sb.upgrade_segments(raw, LEGACY_APP, OLD_APP, folder))
                self.mount()
                self.assertEqual([self.cpp.reads(i) for i in range(4)], [0, 0, 3, 0])
            with self.assertRaises(ValueError):
                sb.preinstall_segments(LEGACY_APP, folder, (2,))
            with self.assertRaises(ValueError):
                sb.preinstall_segments(OLD_APP, folder, (3,))
            for mask in range(8):
                ids = tuple(i for i in range(3) if mask & 1 << i)
                parts = sb.preinstall_segments(OLD_APP, folder, ids)
                self.assertNotIn(0x760000, parts)
                self.raw = apply(bytearray(BLANK), parts)
                self.mount()
                self.assertEqual([self.cpp.reads(i) for i in range(4)], [3 if i in ids else 0 for i in range(4)])

    def test_four_to_three_keeps_other_flags_and_old_transfer(self):
        self.assertEqual([sb.slots_for(app) for app in (LEGACY_APP, FOUR_APP, NEW_APP)], [2, 4, 3])
        self.assertEqual(sb.NAMES, ('voice.zip', 'radio.zip', 'calendar.zip'))
        old = sb.factory_segments({0: self.voice, 1: self.radio, 2: self.calendar, 3: self.presence}, BUILD, 4)
        apply(self.raw, old)
        records = sb._read_index(self.raw)[-1]
        apply(self.raw, {sb.DIRECTORIES[0]: sb._directory(records, 3, 0b1101)})
        # 原版换机仍能带走完整四项。旧版第四项没有新版原生包，升级不能再读取它。
        transferred = apply(bytearray(BLANK), sb.migration_segments(self.raw, FOUR_APP))
        self.assertEqual(sb.snapshot(transferred, BUILD)[3]['image'], PRESENCE)
        self.assertFalse(sb.snapshot(transferred, BUILD)[1]['autostart'])
        with tempfile.TemporaryDirectory() as d:
            folder = Path(d)
            for i, data in enumerate((VOICE, RADIO, CAL)):
                (folder / sb.NAMES[i]).write_bytes(sb.make_zip(i, data[::-1], NEW, self.key))
            updates = sb.upgrade_segments(self.raw, FOUR_APP, NEW_APP, folder)
            self.assertEqual(set(updates), {0x770000, 0xA40000, 0xAC0000, 0xAD0000, 0xAF1000})
            apply(self.raw, updates)
            self.assertEqual(sb._read_index(self.raw)[1:4], (5, 7, 0))
            self.assertFalse(any(sb._read_index(self.raw)[4][3]))
            self.assertEqual(set(sb.snapshot(self.raw, NEW)), {0, 1, 2})
            self.mount(NEW)
            self.assertEqual([self.cpp.reads(i) for i in range(4)], [3, 1, 3, 0])
            self.assertEqual(self.raw[0x760000:0x760000+len(PRESENCE)], PRESENCE)
            copy = sb.migration_segments(self.raw, NEW_APP)
            self.assertNotIn(0x760000, copy)
            with self.assertRaises(ValueError):
                sb.upgrade_segments(self.raw, NEW_APP, FOUR_APP, folder)

    def test_four_to_three_all_installation_combinations(self):
        # 不因已有第四项而恢复用户卸载的日历，也不重新打开原本关闭的自启。
        old = (self.voice, self.radio, self.calendar, self.presence)
        with tempfile.TemporaryDirectory() as d:
            folder = Path(d)
            for i, filename in enumerate(sb.NAMES):
                (folder / filename).write_bytes(sb.make_zip(i, bytes([i]) * 4096, NEW, self.key))
            for mask in range(16):
                with self.subTest(mask=mask):
                    installed = {i: blob for i, blob in enumerate(old) if mask & 1 << i}
                    self.raw[:] = BLANK
                    apply(self.raw, sb.factory_segments(installed, BUILD, 4))
                    records = sb._read_index(self.raw)[-1]
                    auto = mask & 0b1010
                    apply(self.raw, {sb.DIRECTORIES[0]: sb._directory(records, 3, auto)})
                    updates = sb.upgrade_segments(self.raw, FOUR_APP, NEW_APP, folder)
                    self.assertNotIn(0xAE0000, updates)
                    apply(self.raw, updates)
                    self.mount(NEW)
                    self.assertEqual(set(sb.snapshot(self.raw, NEW)), set(installed) - {3})
                    self.assertEqual(sb._read_index(self.raw)[1], auto & 7)
                    self.assertFalse(self.cpp.reads(3))

    def test_four_to_three_presence_only_forgets_autostart_without_packages(self):
        apply(self.raw, sb.factory_segments({3: self.presence}, BUILD, 4))
        with tempfile.TemporaryDirectory() as d:
            updates = sb.upgrade_segments(self.raw, FOUR_APP, NEW_APP, Path(d))
            self.assertEqual(set(updates), {sb.DIRECTORIES[0]})
            apply(self.raw, updates)
            self.assertEqual(sb._read_index(self.raw)[1:4], (0, 0, 0))
            self.assertFalse(sb.snapshot(self.raw, NEW))
            self.mount(NEW)
            self.assertFalse(any(self.cpp.reads(i) for i in range(4)))
            self.assertTrue(self.upload(1, sb.make_zip(1, RADIO, NEW, self.key)))
            self.assertTrue(self.cpp.applySlot(1))
            self.assertEqual(set(sb.snapshot(self.raw, NEW)), {1})

    def test_413_layout_and_downgrade_guards(self):
        import struct
        origin = sb.API_MARKER + BUILD + sb.TTS_MARKER + b'/asr-model'
        release = origin + sb.RADIO_MARKER
        old_voice = sb.make_zip(0, b'v'*0xd0000, BUILD, self.key, 0x040c01)
        old_radio = sb.make_zip(1, RADIO, BUILD, self.key, 0x040c01)
        voice = sb.make_zip(0, b'a'*0x90000, BUILD, self.key, sb.RADIO_VERSION)
        radio = sb.make_zip(1, b'r'*0x40000, BUILD, self.key, sb.RADIO_VERSION)
        small = sb.make_zip(1, RADIO, BUILD, self.key, sb.RADIO_VERSION)
        provider = struct.pack('<5I', 0x31535454, 12000, 15000, 240000, 0x42700040) + b'p'*90000
        tts = sb.make_zip(3, provider, sb.TTS_ABI, self.key, 0x040e00)
        # 即使独立 TTS 先升级，4.12 的电台仍在旧插槽。
        old = sb.factory_segments({0: old_voice, 1: old_radio, 3: tts}, BUILD, 4)
        self.assertEqual(old[0x740000], RADIO)
        self.assertEqual(sb.snapshot(apply(self.raw, old), BUILD)[1]['image'], RADIO)
        with self.assertRaisesRegex(ValueError, '降级'):
            sb.upgrade_segments(BLANK, release, origin, None)
        with self.assertRaises(ValueError):
            sb.migration_segments(self.raw, release)
        for slot, size in ((0, 0x90001), (1, 0x40001)):
            with self.assertRaises(ValueError):
                sb.make_zip(slot, bytes(size), BUILD, self.key, sb.RADIO_VERSION)
        for pair in ((voice, old_radio), (old_voice, radio)):
            with self.assertRaises(ValueError):
                sb.factory_segments(dict(enumerate(pair)), BUILD, 4)
        with self.assertRaises(ValueError):
            sb.factory_segments({1: small}, BUILD, 2)
        # 同一构建标识也不得误装两种布局中碰巧都能放下的电台。
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            for target, invalid in ((origin, small), (release, old_radio)):
                (folder/'radio.zip').write_bytes(invalid)
                with self.assertRaisesRegex(ValueError, '布局'):
                    sb.preinstall_segments(target, folder, (1,))
            (folder/'radio.zip').write_bytes(radio)
            (folder/'tts.zip').write_bytes(tts)
            parts = sb.preinstall_segments(release, folder, (1, 3))
            self.assertEqual(parts[0x6c0000], b'r'*0x40000)
            self.assertEqual(parts[0x700000], provider)
            self.assertNotIn(0x740000, parts)
        all_parts = sb.factory_segments({0: voice, 1: radio, 2: self.calendar, 3: tts}, BUILD, 4)
        self.assertEqual(set(all_parts), {0x630000, 0x6c0000, 0x700000, 0x750000, *sb.DIRECTORIES})
        src = apply(bytearray(BLANK), all_parts)
        self.assertEqual(sb.migration_segments(src, release), all_parts)
        self.assertEqual(sb.upgrade_segments(src, release, release, None), {})
        with self.assertRaises(ValueError):
            sb.migration_segments(src, origin)

    def test_413_relayout_preserves_voice_radio_tts_and_schedule(self):
        import struct
        source = sb.API_MARKER + BUILD + sb.TTS_MARKER + b'/asr-model'
        target = sb.API_MARKER + NEW + sb.TTS_MARKER + sb.RADIO_MARKER + b'/asr-model'
        provider = struct.pack('<5I', 0x31535454, 12000, 15000, 240000, 0x42700040) + b't'*80000
        old = {0: self.voice, 1: self.radio, 2: self.calendar,
               3: sb.make_zip(3, provider, sb.TTS_ABI, self.key, 0x040b00)}
        apply(self.raw, sb.factory_segments(old, BUILD, 4))
        records = sb._read_index(self.raw)[-1]
        apply(self.raw, {sb.DIRECTORIES[0]: sb._directory(records, 3, 0b1101)})
        self.raw[0xa80000:0xac0000] = b'Z'*0x40000
        self.raw[0xaf2000:0xb00000] = b'C'*0xe000
        previous = bytes(self.raw)
        payload = (b'A'*0x90000, b'R'*0x40000, CAL)
        with tempfile.TemporaryDirectory() as tmp:
            for i, data in enumerate(payload):
                blob = sb.make_zip(i, data, NEW, self.key, sb.RADIO_VERSION)
                (Path(tmp)/sb.LOCAL_NAMES[i]).write_bytes(blob)
            patch = sb.upgrade_segments(self.raw, source, target, Path(tmp))
        self.assertEqual(set(patch), {0x770000, 0xa40000, 0xad0000, 0xaf1000})
        apply(self.raw, patch)
        self.assertEqual(self.raw[:0x770000], previous[:0x770000])
        self.assertEqual(self.raw[0x800000:0xa40000], previous[0x800000:0xa40000])
        self.assertEqual(self.raw[0xa80000:0xad0000], previous[0xa80000:0xad0000])
        self.assertEqual(self.raw[0xaf2000:], previous[0xaf2000:])
        pending = sb.snapshot(self.raw, NEW)
        self.assertEqual([pending[i]['image'] for i in range(4)], [*payload, provider])
        self.assertEqual([pending[i]['pending'] for i in range(4)], [True, True, True, False])
        self.assertFalse(pending[1]['autostart'])
        migrated = apply(bytearray(BLANK), sb.migration_segments(self.raw, target))
        self.assertFalse(any(v['pending'] for v in sb.snapshot(migrated, NEW).values()))
        self.assertEqual(migrated[0x6c0000:0x700000], payload[1])
        self.assertEqual(migrated[0xa40000:0xaf0000], BLANK[0xa40000:0xaf0000])
        # 用新固件的真实 C++ 事务逻辑演练首次启动、网络更新、掉电重试和卸载。
        bank = self.cpp413
        if bank is None:
            self.skipTest('缺少主机 C++ 编译器')
        def mount():
            self.assertTrue(bank.start((ct.c_ubyte * len(self.raw)).from_buffer(self.raw), self.handler, NEW))
        mount()
        self.assertEqual([bank.reads(i) for i in range(4)], [3, 1, 3, 3])
        self.assertEqual(self.raw[0x6c0000:0x700000], payload[1])
        self.assertEqual(self.raw[0x700000:0x700000+len(provider)], provider)
        update = sb.make_zip(1, b'U'*0x40000, NEW, self.key, sb.RADIO_VERSION+1)
        self.assertTrue(bank.upload(1, update, len(update), len(update)))
        self.assertEqual(self.raw[0xa40000:0xa80000], b'U'*0x40000)
        bank.failAfter(3)
        self.assertFalse(bank.applySlot(1))
        self.assertTrue(sb.snapshot(self.raw, NEW)[1]['pending'])
        mount()
        self.assertEqual(sb.snapshot(self.raw, NEW)[1]['image'], b'U'*0x40000)
        self.assertTrue(bank.removeSlot(1, 0))
        self.assertEqual(self.raw[0x6c0000:0x700000], BLANK[0x6c0000:0x700000])
        self.assertEqual(self.raw[0xa40000:0xa80000], BLANK[0xa40000:0xa80000])
        self.assertEqual(self.raw[0x630000:0x6c0000], payload[0])
        self.assertEqual(self.raw[0x700000:0x700000+len(provider)], provider)
        self.assertEqual(self.raw[0xa80000:0xac0000], previous[0xa80000:0xac0000])
        self.assertEqual(self.raw[0xaf2000:], previous[0xaf2000:])

    def test_calendar_redundancy_and_migration(self):
        payload = b'{"year":2028,"days":[]}'
        data = sb.CAL_HEADER.pack(b'CAL1', 8, len(payload), zlib.crc32(payload)) + payload
        first, second = sb.CALENDAR
        apply(self.raw, {first: data + b'other', second: data[:-5]})
        self.assertEqual(sb.migration_segments(self.raw, OLD_APP), {first: data})
        self.assertEqual(sb.migration_segments(self.raw, LEGACY_APP), {})
        self.raw[first + 20] ^= 1
        with self.assertRaises(ValueError):
            sb.migration_segments(self.raw, OLD_APP)

    def test_calendar_bound_audio_transfer(self):
        first = sb.CALENDAR[0]
        for n in (24192, 24256, 24257):
            payload = b'{"rev":1,"audio":"' + b'a' * 32 + b'"}'
            payload = payload.ljust(n)
            data = sb.CAL_HEADER.pack(b'CAL1', 2, n, zlib.crc32(payload)) + payload
            apply(self.raw, {first: data})
            if n <= 24256:
                self.assertEqual(sb.calendar_segments(self.raw), {first: data})
            else:
                with self.assertRaises(ValueError):
                    sb.calendar_segments(self.raw)

    def test_tools_verify_and_rebuild_real_transfer_plan(self):
        sys.path.insert(0, str(HERE.parents[1] / 'tools' / 'flash'))
        import device
        import firmware
        import transfer
        import nvs_sync as nvs
        package = HERE.parents[1] / 'packages' / 'firmware' / 'esp32-s3-bank-speaker.zip'
        if not package.is_file():
            self.skipTest('未下载正式固件包')
        plan = firmware.make_plan(firmware.inspect_package(package), 'factory')
        apply(self.raw, plan.segments)
        # 使用现有发行包的固定资源与引导，构造只包含识别标记的最小测试应用。
        body = b'XiaoZhi 1.54 ST7789 fishApi luaApi CBR1-' + plan.layout.encode() + b' speaker-v1 ' + OLD_APP
        body += plan.segments[0x800000][8:12] + plan.segments[0xB00000][8:12]
        header = bytearray(24)
        header[0], header[1], header[12], header[23] = 0xe9, 1, 9, 1
        app = bytes(header) + b'\0' * 4 + len(body).to_bytes(4, 'little') + body
        app += bytes(16 - len(app) % 16)
        app += hashlib.sha256(app).digest()
        # OLD_APP 需使用其原始单一应用分区，新版有独立模型区。
        apply(self.raw, {0x8000: device._partitions(), 0x10000: app})
        apply(self.raw, self.factory)
        spaces = {nvs.APP: nvs._namespace(nvs.APP, 1)}
        self.raw[transfer.NVS] = nvs._pack(spaces, {})
        self.assertEqual(transfer.inspect_source(self.raw), 's3-speaker')
        payload = b'{"events":[]}'
        data = sb.CAL_HEADER.pack(b'CAL1', 3, len(payload), zlib.crc32(payload)) + payload
        apply(self.raw, {sb.CALENDAR[0]: data})
        moved = transfer.build_image(bytes(self.raw), BLANK)
        self.assertEqual(sb.calendar_segments(moved), {sb.CALENDAR[0]: data})
        self.raw[sb.CALENDAR[0]:sb.CALENDAR[0]+len(data)] = b'\xff' * len(data)
        cleared = transfer.build_image(bytes(self.raw), moved)
        self.assertEqual(sb.calendar_segments(cleared), {})
        self.assertEqual(sb.snapshot(moved, BUILD)[1]['image'], RADIO)
        self.assertEqual(moved[0x630000:0x630000+len(VOICE)], VOICE)
        self.assertEqual(moved[0xA40000:0xAF0000], BLANK[0xA40000:0xAF0000])
        self.raw[0x740000] ^= 1
        with self.assertRaises(ValueError):
            transfer.build_image(bytes(self.raw), BLANK)
        self.assertEqual(device.servicebank.PUBLISHER, sb.PUBLISHER)

    def test_tools_cross_build_and_transfer(self):
        apply(self.raw, self.factory)
        self.mount()
        self.assertEqual(sb.upgrade_segments(self.raw, OLD_APP, OLD_APP, self.folder), {})
        self.assertTrue(self.cpp.setAuto(1, 0))
        with tempfile.TemporaryDirectory() as d:
            with self.assertRaises(ValueError):
                sb.upgrade_segments(self.raw, OLD_APP, NEW_APP, Path(d))
        for i, data in enumerate((VOICE, RADIO, CAL)):
            (self.folder / sb.NAMES[i]).write_bytes(sb.make_zip(i, data[::-1], NEW, self.key))
        updates = sb.upgrade_segments(self.raw, OLD_APP, NEW_APP, self.folder)
        self.assertEqual(set(updates), {0x770000, 0xA40000, 0xAC0000, 0xAF1000})
        apply(self.raw, updates)
        pending = sb.snapshot(self.raw, NEW)
        self.assertTrue(pending[0]['pending'])
        self.assertFalse(pending[1]['autostart'])
        target = apply(bytearray(BLANK), sb.migration_segments(self.raw, NEW_APP))
        self.mount(NEW)
        self.assertEqual(self.cpp.reads(0), 3)
        self.assertEqual(self.cpp.reads(1), 1)
        self.raw = target
        self.mount(NEW)
        self.assertEqual(self.cpp.countWrites(), 0)
        self.assertEqual(sb.snapshot(target, NEW)[0]['image'], VOICE[::-1])
        self.assertEqual(self.cpp.reads(1), 1)
        self.raw = apply(bytearray(BLANK), sb.upgrade_segments(BLANK, b'speaker-v1 /voice', NEW_APP, self.folder))
        self.mount(NEW)
        self.assertEqual(self.cpp.reads(0), 3)
        self.assertEqual(self.cpp.reads(1), 0)
        self.assertEqual(self.cpp.reads(2), 3)


class ShippedServices(unittest.TestCase):
    def test_factory_application_and_plugins_are_one_build(self):
        from zipfile import ZipFile
        root = HERE.parents[1] / 'packages'
        with ZipFile(root/'firmware/esp32-s3-bank-speaker.zip') as f:
            app = f.read('app-0x010000.bin')
            self.assertLessEqual(len(f.read('resources-0x400000.bin')), 0x230000)
        with ZipFile(root/'engine-speaker.zip') as f:
            self.assertEqual(f.read('app-0x010000.bin'), app)
        build = sb.build_id(app)
        self.assertTrue(build)
        self.assertNotEqual(build, bytes(range(128,160)))
        count = sb.slots_for(app)
        self.assertEqual(count, 4)
        self.assertTrue(sb.offline(app))
        bundles = {i: (root/'plugins'/n).read_bytes() for i,n in enumerate(sb.LOCAL_NAMES)}
        for i, data in bundles.items():
            info = sb.inspect_zip(data, build)
            self.assertEqual(i, info['id'])
            self.assertNotIn(info['image'][128:1024], app)
            if i == 3:
                self.assertEqual(sb.inspect_zip(data, BUILD)['build'], sb.TTS_ABI)
            else:
                with self.assertRaises(ValueError):
                    sb.inspect_zip(data, BUILD)
        full = apply(bytearray(BLANK), sb.factory_segments(bundles, build, count))
        self.assertEqual(set(sb.snapshot(full, build)), set(range(count)))
        self.assertFalse(sb.upgrade_segments(full, app, app, root/'plugins'))


if __name__ == '__main__':
    unittest.main()
