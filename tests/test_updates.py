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


class OptionalApps(unittest.TestCase):
    packages = ('com.google.android.youtube', 'com.facebook.katana',
                'com.instagram.android', 'com.twitter.android')

    def resolve(self, rows, status=0):
        script = (ROOT / 'module' / 'smooth.sh').read_text()
        lookup = script[script.index('packages=$(pm'):script.index('pid=$!')]
        lookup = lookup.replace('/system/bin/nohup "$bin" run', 'printf "%s "')
        lookup = lookup.split('</dev/null')[0]
        mock = ('set -eu\npm() { [ "$*" = "list packages --user 0 -U" ] || return 1\n'
                'printf "%s\\n" "$ROWS"\nreturn "$STATUS"\n}\npidof() { echo 456; }\n')
        return subprocess.run(['/system/bin/sh', '-c', mock + lookup], text=True,
                              env=dict(os.environ, ROWS=rows, STATUS=str(status)),
                              capture_output=True)

    def test_all_installed_subsets_keep_fixed_positions(self):
        for mask in range(16):
            with self.subTest(mask=mask):
                rows = ['package:com.instagram.android.other uid:10111']
                expected = ['0'] * 4
                for i, name in enumerate(self.packages):
                    if mask & (1 << i):
                        rows.append(f'package:{name} uid:{10100+i}')
                        expected[i] = str(10100+i)
                result = self.resolve('\n'.join(rows))
                self.assertEqual(result.returncode, 0, result.stderr)
                expected.insert(3, '456')
                self.assertEqual(result.stdout.split(), expected)

    def test_lookup_failure_and_invalid_owner(self):
        for rows, status in [('', 0), ('package:other uid:10001', 1),
                             ('package:com.instagram.android uid:99910503', 0),
                             ('package:com.twitter.android uid:0', 0)]:
            self.assertNotEqual(self.resolve(rows, status).returncode, 0)
