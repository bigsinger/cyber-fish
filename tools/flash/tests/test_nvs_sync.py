"""离线设置迁移回归，只使用在内存构造的假记录。"""
import binascii
import struct
import sys
import unittest
import uuid
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import nvs_sync as sync


def crc(data):
    return binascii.crc32(data, 0xffffffff)


def header(space, key, kind, tail, span=1, seq=255):
    head = bytes((space, kind, span, seq))
    suffix = key.ljust(16, b'\0') + tail.ljust(8, b'\xff')
    return head + struct.pack('<I', crc(head + suffix)) + suffix


def name(key, n):
    return header(0, key, 1, bytes((n,)))


def scalar(space, key, value, size=1):
    return header(space, key, size, value.to_bytes(size, 'little'))


def variable(space, key, data, kind, seq=255):
    span = 1 + (len(data) + 31) // 32
    meta = struct.pack('<HHI', len(data), 0xffff, crc(data))
    return header(space, key, kind, meta, span, seq) + data.ljust(32 * (span - 1), b'\xff')


def blob(space, key, data, cut=0, start=0):
    pieces = (data[:cut], data[cut:]) if cut else (data,)
    rows = [variable(space, key, v, 66, start + i) for i, v in enumerate(pieces)]
    rows.append(header(space, key, 72, struct.pack('<IBB', len(data), len(pieces), start)))
    return rows


def page(rows, seq=8, full=False, dead=0):
    content = b''.join(rows)
    slots = len(content) // 32
    assert slots <= 126 and len(content) == slots * 32
    head = struct.pack('<IIB', 0xfffffffc if full else 0xfffffffe, seq, 254).ljust(28, b'\xff')
    bitmap = [0] * dead + [2] * (slots - dead) + [3] * (128 - slots)
    mask = sum(n << (2*i) for i, n in enumerate(bitmap))
    return (head + struct.pack('<I', crc(head[4:])) +
            mask.to_bytes(32, 'little') + content).ljust(4096, b'\xff')


def image(*pages):
    return b''.join(pages).ljust(24576, b'\xff')


def inspect(test, data):
    """独立检查页面、位图、头部与数据校验，按命名空间对比有效原始条目。"""
    test.assertEqual(len(data), 24576)
    test.assertTrue(data.endswith(b'\xff' * 4096))
    namespaces = {}
    groups = {}
    active = 0
    for offset in range(0, len(data), 4096):
        p = data[offset:offset+4096]
        if p == b'\xff' * 4096:
            continue
        state, seq, version = struct.unpack_from('<IIB', p)
        test.assertIn(state, (0xfffffffc, 0xfffffffe))
        active += int(state == 0xfffffffe)
        test.assertEqual(version, 254)
        test.assertEqual(crc(p[4:28]), int.from_bytes(p[28:32], 'little'))
        bitmap = [(p[32 + i//4] >> (i%4 * 2)) & 3 for i in range(126)]
        n = 0
        while n < 126:
            if bitmap[n] != 2:
                n += 1
                continue
            pos = 64 + n*32
            ns, kind, span, idx = p[pos:pos+4]
            test.assertGreater(span, 0)
            test.assertEqual(bitmap[n:n+span], [2]*span)
            row = p[pos:pos+span*32]
            test.assertTrue(crc(row[:4] + row[8:32]) == int.from_bytes(row[4:8], 'little'))
            if kind in (33, 65, 66):
                size = int.from_bytes(row[24:26], 'little')
                test.assertTrue(crc(row[32:32+size]) == int.from_bytes(row[28:32], 'little'))
            key = row[8:24].split(b'\0')[0]
            if ns == 0:
                namespaces[row[24]] = key
            else:
                groups.setdefault((ns, key), []).append(row)
            n += span
    test.assertEqual(active, 1)
    return {(namespaces[ns], key): rows for (ns, key), rows in groups.items()}


def payload(group):
    return b''.join(r[32:32+int.from_bytes(r[24:26], 'little')]
                    for r in sorted(group, key=lambda a: a[3]) if r[1] in (33, 65, 66))


def voice(seed, provider, enabled=1, version=0x39):
    return (struct.pack('<IH4B', 0x31584256, 30 + seed, enabled, 1, 1, provider) +
            b'demo.clock'.ljust(32, b'\0') + bytes((seed,)) * 240 + b'\0' +
            bytes((seed,)) * 256 + b'\0' + bytes((1, 10, version, 1)))


APP, NET = b'lagoon', b'lagoonNet'
HOME, TALK, ID = (NET, b'home'), (APP, b'voice-v1'), (APP, b'voice-uuid')
LABEL = b'00000000-0000-4000-8000-000000000001\0'


class MigrationTests(unittest.TestCase):
    def setUp(self):
        self.form = voice(1, 0)
        self.origin = image(page([
            name(APP, 7), name(NET, 1), name(b'foreign', 2),
            scalar(2, b'foreign', 3), scalar(7, b'unknown', 1),
            scalar(7, b'layout3', 7, 4), scalar(7, b'prism', 2),
            scalar(7, b'speaker-v1', 100, 8), *blob(7, b'voice-map', b'delta'),
            *blob(7, b'tips4', bytes(67), 34, 128), *blob(7, b'cbp2', bytes(811), 600),
            *blob(7, b'voice-v1', self.form, 120, 128), variable(7, b'voice-uuid', LABEL, 33),
            scalar(1, b'apSuffix', 0x8BAD, 2), *blob(1, b'home', bytes(98), 50)
        ]))
        self.dest = voice(2, 1, enabled=0)
        self.target = image(page([
            name(APP, 1), name(NET, 7), name(b'calibration', 3),
            scalar(1, b'view', 12), scalar(1, b'unknown', 9),
            *blob(1, b'voice-v1', self.dest, 200), variable(1, b'voice-uuid', LABEL[:-2]+b'2\0', 33),
            scalar(7, b'apSuffix', 0xBEEF, 2), *blob(7, b'home', b'C'*98), *blob(3, b'raw', b'D'*127)
        ]))

    def test_default_retains_opaque_records_and_reindexes(self):
        result = sync.build(self.origin, self.target)
        self.assertEqual(result, sync.build(self.origin, result))
        after = inspect(self, result)
        before = inspect(self, self.target)
        original = inspect(self, self.origin)
        for key in (HOME, TALK, ID, (APP, b'unknown'), (b'calibration', b'raw')):
            self.assertTrue(after[key] == before[key])
        self.assertNotIn((APP, b'view'), after)
        self.assertNotIn((b'foreign', b'foreign'), after)
        for key in (b'voice-map', b'tips4', b'cbp2', b'layout3', b'speaker-v1', b'prism'):
            rows = after[APP, key]
            self.assertTrue(all(r[0] == 1 for r in rows))
            self.assertTrue([r[8:] for r in rows] == [r[8:] for r in original[APP, key]])

    def test_radio_saved_stations_are_migrated_without_old_entries(self):
        origin = image(page([name(APP, 7), variable(7, b'radio0', b'one\nhttp://example.org/live\0', 33),
                             variable(7, b'radio5', b'two\nhttps://example.org/live\0', 33)]))
        target = image(page([name(APP, 1), variable(1, b'radio1', b'old\nhttps://example.org/a\0', 33),
                             variable(1, b'radio19', b'old\nhttps://example.org/b\0', 33)]))
        result = inspect(self, sync.build(origin, target))
        original = inspect(self, origin)
        for name_ in (b'radio0', b'radio5'):
            self.assertEqual(result[APP, name_][0][8:], original[APP, name_][0][8:])
        self.assertNotIn((APP, b'radio1'), result)
        self.assertNotIn((APP, b'radio19'), result)

    def test_all_twenty_radio_stations_across_pages(self):
        # 48 字节名称和 320 字节地址加换行和结尾零，每条占 13 个 NVS 项。
        stations = {}
        for i in range(20):
            title = ('广播' * 7 + f'{i:06d}').encode('utf-8')
            url = f'https://example.invalid/{i}/'.encode('ascii').ljust(320, b'x')
            stations[f'radio{i}'.encode('ascii')] = title + b'\n' + url + b'\0'
        rows = [variable(7, key, data, 33) for key, data in stations.items()]
        origin = image(page([name(APP, 7), *rows[:9]], seq=1, full=True),
                       page(rows[9:18], seq=2, full=True), page(rows[18:], seq=3))
        # 上限之外的键不属于电台配置，保留目标设备的值。
        target = image(page([name(APP, 1), scalar(1, b'radio20', 8)]))
        result = sync.build(origin, target)
        after = inspect(self, result)
        for key, data in stations.items():
            self.assertEqual(payload(after[APP, key]), data)
        self.assertEqual(after[APP, b'radio20'], inspect(self, target)[APP, b'radio20'])
        self.assertEqual(sync.build(origin, result), result)

    def test_hotspot_suffix_is_always_device_local(self):
        key = (NET, b'apSuffix')
        before = inspect(self, self.target)
        for copy in (True, False):
            result = sync.build(self.origin, self.target, copy_network=copy)
            self.assertEqual(inspect(self, result)[key], before[key])
            fresh = sync.build(self.origin, image(), copy_network=copy)
            self.assertNotIn(key, inspect(self, fresh))

    def test_presence_control_migrates_without_measurements(self):
        for setting in range(6):
            src = image(page([name(APP, 7), scalar(7, b'wifi-dot', setting)]))
            state = inspect(self, sync.build(src, self.target))
            self.assertEqual(state[APP, b'wifi-dot'][0][24], setting)
        with self.assertRaises(ValueError):
            sync.build(image(page([name(APP, 7), scalar(7, b'wifi-dot', 6)])), self.target)

    def test_optional_network_only(self):
        after = inspect(self, sync.build(self.origin, self.target, copy_network=True))
        self.assertTrue(payload(after[HOME]) == bytes(98))
        self.assertTrue(all(row[0] == 7 for row in after[HOME]))
        self.assertTrue(payload(after[TALK]) == self.dest)
        self.assertTrue(payload(after[ID]) != LABEL)

    def test_merge_voice_behavior_does_not_copy_identity(self):
        result = sync.build(self.origin, self.target, copy_voice=True)
        after = inspect(self, result)
        self.assertTrue(payload(after[HOME]) == b'C'*98)
        self.assertTrue(payload(after[ID]) == LABEL[:-2] + b'2\0')
        self.assertTrue(payload(after[TALK]) ==
                        self.form[:9] + self.dest[9:10] + self.form[10:42] + self.dest[42:540] + self.form[540:])
        self.assertTrue(sync.build(self.origin, result, copy_voice=True) == result)

    def test_blank_board_and_identity(self):
        default = inspect(self, sync.build(self.origin, image()))
        self.assertFalse(any(key in default for key in (HOME, TALK, ID)))
        a, b = [inspect(self, sync.build(self.origin, image(), copy_voice=True,
                                         copy_network=True)) for _ in range(2)]
        self.assertTrue(payload(a[HOME]) == bytes(98))
        self.assertTrue(payload(a[TALK])[9] == 1 and payload(a[TALK])[42:540] == bytes(498))
        self.assertEqual(uuid.UUID(payload(a[ID])[:-1].decode('ascii')).version, 4)
        self.assertTrue(payload(a[ID]) != payload(b[ID]) and payload(a[ID]) != LABEL)

    def test_offline_asr_config(self):
        cfg = struct.pack('<IH5B32sx', 0x31525341, 90, 1, 1, 0, 6, 1, b'farm')
        source = image(page([name(APP, 2), *blob(2, b'asr-local', cfg),
                             *blob(2, b'voice-v1', self.form)]))
        after = inspect(self, sync.build(source, self.target))
        self.assertEqual(payload(after[APP, b'asr-local']), cfg)
        self.assertEqual(payload(after[TALK]), self.dest)

    def test_legacy_voice_and_absent_settings(self):
        for data, expected in ((voice(1, 0, 0)[:540], bytes((0, 6, 0x39, 0))),
                               (voice(1, 0, 0, 0x38)[:-1]+b'\x15', bytes((1, 10, 0x39, 1)))):
            source = image(page([name(APP, 2), *blob(2, b'voice-v1', data)]))
            after = inspect(self, sync.build(source, image(), copy_voice=True))
            self.assertNotIn(ID, after)
            self.assertTrue(payload(after[TALK])[540:] == expected)
        source = image(page([name(APP, 8)]))
        after = inspect(self, sync.build(source, self.target, copy_network=True, copy_voice=True))
        before = inspect(self, self.target)
        self.assertTrue(all(after[k] == before[k] for k in (HOME, TALK, ID)))

    def test_cross_page_and_inactive_entries(self):
        split = blob(4, b'voice-map', b'X'*4533, 2300, 128)
        first = page([scalar(4, b'prism', 7), name(APP, 4), split[0]], 32, True, 1)
        last = page([split[1], split[2], scalar(4, b'prism', 1)], 33)
        after = inspect(self, sync.build(image(last, first), self.target))
        self.assertTrue(payload(after[APP, b'voice-map']) == b'X'*4533)
        self.assertTrue(after[APP, b'prism'][0][24] == 1)

    def test_fails_closed_on_damage(self):
        for position in (12, 64+15, 64+32*9+32):
            damaged = bytearray(self.origin)
            damaged[position] ^= 1
            with self.assertRaises(ValueError):
                sync.build(bytes(damaged), self.target)
        a = scalar(1, b'prism', 1)
        chunk = blob(1, b'pets3', bytes(27))
        for rows in ([a], [name(APP, 1), name(NET, 1)], [name(APP, 1), a, a],
                     [name(APP, 1), chunk[0]], [name(APP, 1), chunk[1]],
                     [name(APP, 1), scalar(1, b'prism', 1, 4)]):
            with self.assertRaises(ValueError):
                sync.build(image(page(rows)), self.target)
        with self.assertRaises(ValueError):
            sync.build(image(), self.target)
        with self.assertRaises(ValueError):
            sync.build(self.origin, b'')
        with self.assertRaises(ValueError):
            sync.build(self.origin, self.target, copy_network='False')

    def test_no_space_no_partial_output(self):
        pages = [page(([name(b'protected', 5)] if i == 0 else []) +
                      blob(5, bytes((65+i,)), bytes(3800)), i, i != 4) for i in range(5)]
        with self.assertRaises(ValueError):
            sync.build(self.origin, image(*pages))


if __name__ == '__main__':
    unittest.main()
