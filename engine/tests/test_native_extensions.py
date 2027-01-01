"""在桌面端运行原生插件的 C++ 模拟，无需开发板、串口或网络。"""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


CHECKS = Path(__file__).resolve().parent / 'checks'


class NativeServices(unittest.TestCase):
    def check(self, name):
        compiler = os.environ.get('CXX') or shutil.which('cl') or shutil.which('g++') or shutil.which('clang++')
        if not compiler:
            self.skipTest('需要 C++14 编译器或 Visual Studio 开发者终端')
        win = Path(compiler).stem.lower() == 'cl'
        with tempfile.TemporaryDirectory() as folder:
            target = Path(folder) / ('check.exe' if os.name == 'nt' else 'check')
            options = (['/nologo', '/utf-8', '/std:c++14', '/EHsc', '/D_CRT_SECURE_NO_WARNINGS', '/Fe:' + str(target)]
                       if win else ['-std=c++14', '-o', str(target)])
            subprocess.run([compiler, *options, str(CHECKS / (name + '.cpp'))], cwd=folder, check=True)
            subprocess.run([str(target)], cwd=folder, timeout=30, check=True)

    def test_optional_lua_addon(self):
        cpp = os.environ.get('CXX') or shutil.which('cl') or shutil.which('g++') or shutil.which('clang++')
        if not cpp:
            self.skipTest('需要 C++14 编译器或 Visual Studio 开发者终端')
        win = Path(cpp).stem.lower() == 'cl'
        cc = cpp if win else (os.environ.get('CC') or shutil.which('cc') or shutil.which('clang'))
        if not cc:
            self.skipTest('需要 C 编译器构建 Lua 核心')
        sources = sorted((CHECKS.parents[1] / 'third_party/lua').glob('*.c'))
        with tempfile.TemporaryDirectory() as folder:
            target = Path(folder) / ('addon.exe' if win else 'addon')
            opts = ['/nologo', '/utf-8', '/O2', '/D_CRT_SECURE_NO_WARNINGS'] if win else ['-O2']
            subprocess.run([cc, *opts, '/c' if win else '-c', *map(str, sources)], cwd=folder, check=True)
            objects = sorted(Path(folder).glob('*.obj' if win else '*.o'))
            self.assertEqual(len(objects), len(sources))
            link = ['/std:c++14', '/EHsc', '/Fe:' + str(target)] if win else ['-std=c++14', '-o', str(target)]
            subprocess.run([cpp, *opts, *link, str(CHECKS / 'presence-addon.cpp'), *map(str, objects)],
                           cwd=folder, check=True)
            subprocess.run([str(target)], cwd=CHECKS.parents[2], timeout=60, check=True)

    def test_plugin_meter(self):
        self.check("pluginmeter")

    def test_lua_host(self):
        self.check('lua-host')

    def test_calendar_dates(self):
        self.check('calendar-plan')

    def test_calendar_service(self):
        self.check('calendar-native')

    def test_calendar_stream(self):
        self.check('calendar-stream')

    def test_alarm_names(self):
        self.check('alarm-names')

    def test_station_match(self):
        self.check('station-match')

    def test_radio_catalog(self):
        self.check('../../plugins/radio/tests/catalog')


if __name__ == '__main__':
    unittest.main()
