"""通用 ZIP 服务包与源码的一致性、权限和资源预算。"""
from io import BytesIO
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'engine/tools'))
import addon_pack

EXAMPLES = ROOT / 'engine/plugins/examples'


class ServicePack(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.src = Path(folder.name) / 'test'
        shutil.copytree(EXAMPLES / 'life.focus', self.src)

    def change(self, filename, **fields):
        path = self.src / filename
        item = json.loads(path.read_bytes())
        item.update(fields)
        path.write_bytes(json.dumps(item, ensure_ascii=False).encode())

    def test_packages_match_sources(self):
        for key in ('life.focus', 'life.hourly'):
            for store in (True, False):
                ident, data = addon_pack.build(EXAMPLES / key, store)
                self.assertEqual(ident, key)
                with zipfile.ZipFile(BytesIO(data)) as local, zipfile.ZipFile(
                        ROOT / 'packages/addons' / (key + '.zip')) as shipped:
                    self.assertEqual(shipped.namelist(), local.namelist())
                    for name in local.namelist():
                        self.assertEqual(local.read(name), shipped.read(name))
                    self.assertLessEqual(len(data), 98304)

    def test_capabilities_and_required_schema(self):
        for fields in ({'id': 'voice'}, {'id': 'radio'}, {'id': '../escape'},
                       {'api': 9}, {'requires': ['settings', 'gpio']},
                       {'requires': ['timer']}, {'requires': ['settings', 'http.get']}):
            data = json.loads((EXAMPLES / 'life.focus/manifest.json').read_bytes())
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
