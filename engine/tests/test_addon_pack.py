"""通用 ZIP 服务包与源码的一致性、权限和资源预算。"""
from io import BytesIO
import json
from pathlib import Path
import re
import sys
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'engine/tools'))
import addon_pack

GUIDE = ROOT / 'docs/development/通用插件宿主评估.md'


class ServicePack(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.src = Path(folder.name) / 'test'
        self.src.mkdir()
        self.manifest = {'id': 'test.form', 'name': '表单测试', 'api': 1,
                         'entry': 'main.lua', 'version': '1.0', 'ui': 'ui.json',
                         'requires': ['settings']}
        controls = [{'key': 'active', 'label': '启用', 'type': 'switch', 'default': False}]
        for name, obj in [('manifest.json', self.manifest), ('ui.json', {'controls': controls})]:
            (self.src / name).write_bytes(json.dumps(obj, ensure_ascii=False).encode())
        (self.src / 'main.lua').write_bytes(b'function on_event(event) end')

    def change(self, filename, **fields):
        path = self.src / filename
        item = json.loads(path.read_bytes())
        item.update(fields)
        path.write_bytes(json.dumps(item, ensure_ascii=False).encode())

    def test_optional_signal_monitor_is_separate(self):
        ident, data = addon_pack.build(ROOT / 'addons/presence')
        self.assertEqual(ident, 'presence')
        # 不比较不同版本压缩器的字节流，比较实际发给设备的全部文件。
        with zipfile.ZipFile(BytesIO(data)) as built, zipfile.ZipFile(ROOT / 'packages/addons/presence.zip') as shipped:
            self.assertEqual({k: built.read(k) for k in built.namelist()},
                             {k: shipped.read(k) for k in shipped.namelist()})
            self.assertEqual(set(json.loads(shipped.read('manifest.json'))['requires']),
                             {'system.read', 'timer', 'settings'})
        self.assertFalse((ROOT / 'packages/plugins/presence.zip').exists())
        self.assertFalse((ROOT / 'engine/plugins/presence').is_dir() and
                         any((ROOT / 'engine/plugins/presence').glob('*.h')))
        for folder in ('engine/src', 'engine/web'):
            for f in (ROOT / folder).rglob('*'):
                if f.suffix in {'.cpp', '.h', '.js', '.html', '.css'}:
                    for token in ('boxPresence', '"/presence"', 'esp_wifi_set_csi', 'presenceBox', 'Wi-Fi 探人'):
                        self.assertNotIn(token.encode(), f.read_bytes(), str(f))

    def test_documented_package_round_trip(self):
        guide = GUIDE.read_text(encoding='utf8')
        examples = dict(re.findall(r'\*\*(manifest\.json|ui\.json|main\.lua)\*\*\n\n```(?:json|lua)\n(.*?)\n```', guide, re.S))
        self.assertEqual(set(examples), {'manifest.json', 'ui.json', 'main.lua'})
        for name, source in examples.items():
            (self.src / name).write_bytes(source.encode())
        for store in (True, False):
            ident, data = addon_pack.build(self.src, store)
            self.assertEqual(ident, 'life.water')
            self.assertEqual(data, addon_pack.build(self.src, store)[1])
            self.assertLessEqual(len(data), 98304)
            with zipfile.ZipFile(BytesIO(data)) as z:
                self.assertEqual(set(z.namelist()), set(examples))
                for name, source in examples.items():
                    self.assertEqual(z.read(name), source.encode())
                    self.assertEqual(z.getinfo(name).compress_type,
                                     zipfile.ZIP_STORED if store else zipfile.ZIP_DEFLATED)

    def test_capabilities_and_required_schema(self):
        for fields in ({'id': 'voice'}, {'id': 'radio'}, {'id': '../escape'},
                       {'api': 9}, {'requires': ['settings', 'gpio']},
                       {'requires': ['timer']}, {'requires': ['settings', 'http.get']}):
            data = self.manifest.copy()
            data.update(fields)
            self.change('manifest.json', **data)
            with self.assertRaises(ValueError, msg=fields):
                addon_pack.build(self.src)

    def test_duplicate_controls_and_limits(self):
        key = {'key': 'interval', 'type': 'number', 'label': '间隔',
               'min': 1, 'max': 60, 'default': 5}
        for values in ([key, key], [dict(key, default=0)],
                       [dict(key, key='constructor')], [dict(key, label='声' * 22)]):
            self.change('ui.json', controls=values)
            with self.assertRaises(ValueError):
                addon_pack.build(self.src)
        (self.src / 'ui.json').write_bytes(b'{"controls":[],"controls":[]}')
        with self.assertRaises(ValueError):
            addon_pack.build(self.src)

    def test_only_pack_owned_files(self):
        (self.src / 'debug.txt').write_bytes(b'not for release')
        assets = self.src / 'assets'
        assets.mkdir()
        asset = assets / 'note.txt'
        asset.write_text('喝水', encoding='utf8')
        _, data = addon_pack.build(self.src)
        with zipfile.ZipFile(BytesIO(data)) as z:
            self.assertEqual(z.read('assets/note.txt'), '喝水'.encode())
            self.assertNotIn('debug.txt', z.namelist())
        asset.write_bytes(b'a' * 65537)
        with self.assertRaises(ValueError):
            addon_pack.build(self.src)
        asset.write_bytes(b'a' * 65536)
        (assets / 'second').write_bytes(b'b' * 65536)
        with self.assertRaises(ValueError):
            addon_pack.build(self.src)


if __name__ == '__main__':
    unittest.main()
