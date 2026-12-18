import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class ComponentSelection(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.d = Path(temp.name)
        for name in ('analytics-original.conf', 'capcut-original.conf', 'on-update.sh'):
            shutil.copyfile(ROOT / 'module' / name, self.d / name)
        script = self.d / 'on-update.sh'
        script.write_text(script.read_text().replace('/data/adb/lightflow/', str(self.d) + '/'))
        for name, code in [('getprop', 'case "$1" in ro.product.model) echo RMX3741;; *) echo 35;; esac'),
                           ('app_process', 'cat')]:
            mock = self.d / name
            mock.write_text('#!/system/bin/sh\n' + code + '\n')
            mock.chmod(0o755)

    def run_mask(self, mask):
        return subprocess.run(['/system/bin/sh', str(self.d / 'on-update.sh'), str(mask)],
                              capture_output=True, text=True,
                              env=dict(os.environ, PATH=str(self.d) + ':' + os.environ['PATH']))

    def test_single_and_combined(self):
        targets = ['com.instagram.android', 'com.instagram.barcelona', 'com.facebook.orca',
                   'com.facebook.lite', 'com.lemon.lvoverseas']
        for mask in (1, 2, 3, 4, 8, 16, 31):
            result = self.run_mask(mask)
            self.assertEqual(result.returncode, 0, result.stderr)
            expected = [p for i, p in enumerate(targets) if mask & (1 << i)]
            rows = [s.split('/')[0] for s in result.stdout.splitlines()]
            self.assertEqual(set(rows), set(expected))
            self.assertEqual(len(rows), len(expected) + bool(mask & 8))

    def test_invalid_and_disabled(self):
        for mask in ('', -1, 0, 32, '1+2'):
            self.assertNotEqual(self.run_mask(mask).returncode, 0)
        (self.d / 'disable').touch()
        self.assertEqual(self.run_mask(31).stdout, '')
