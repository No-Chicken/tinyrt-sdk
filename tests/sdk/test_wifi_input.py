"""Run the Wi-Fi template through the same guest callbacks as the badge."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


@unittest.skipUnless(os.environ.get('TINYRT_CC'), 'set TINYRT_CC to a native-capable compiler')
class WifiInputTests(unittest.TestCase):
    def test_handoff_and_retry(self):
        cc = Path(os.environ['TINYRT_CC']).resolve()
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / 'wifi-input-tests.exe'
            command = [str(cc)] + (['cc'] if cc.stem == 'zig' else [])
            subprocess.run(command + ['-std=c11', '-O2', '-UNDEBUG', '-I', str(ROOT/'include'),
                                      str(ROOT/'tests/sdk/test_wifi_input.c'), '-o', str(exe)], check=True)
            for case in ('ble', 'pogo', 'timeout'):
                with self.subTest(case=case):
                    subprocess.run([str(exe), case], check=True)
