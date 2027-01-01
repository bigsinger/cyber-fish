"""在桌面端运行原生插件的 C++ 模拟，无需开发板、串口或网络。"""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


CHECKS = Path(__file__).resolve().parent / 'checks'


class NativeServices(unittest.TestCase):
    def check(self, name, csi=None):
        compiler = os.environ.get('CXX') or shutil.which('cl') or shutil.which('g++') or shutil.which('clang++')
        if not compiler:
            self.skipTest('需要 C++14 编译器或 Visual Studio 开发者终端')
        win = Path(compiler).stem.lower() == 'cl'
        with tempfile.TemporaryDirectory() as folder:
            target = Path(folder) / ('check.exe' if os.name == 'nt' else 'check')
            options = (['/nologo', '/utf-8', '/std:c++14', '/EHsc', '/D_CRT_SECURE_NO_WARNINGS', '/Fe:' + str(target)]
                       if win else ['-std=c++14', '-o', str(target)])
            if csi is not None:
                options += [('/D' if win else '-D') + 'CONFIG_ESP32_WIFI_CSI_ENABLED=' + str(csi),
                            ('/I' if win else '-I') + str(CHECKS / 'presence')]
            subprocess.run([compiler, *options, str(CHECKS / (name + '.cpp'))], cwd=folder, check=True)
            subprocess.run([str(target)], cwd=folder, timeout=30, check=True)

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

    def test_wifi_csi(self):
        self.check('presence', 1)

    def test_wifi_rssi(self):
        self.check('presence', 0)


if __name__ == '__main__':
    unittest.main()
