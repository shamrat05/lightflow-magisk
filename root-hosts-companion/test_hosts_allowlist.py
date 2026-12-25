import pathlib
import subprocess
import sys
import tempfile
import unittest

SCRIPT = pathlib.Path(__file__).resolve().with_name("hosts_allowlist.py")


class OfflineCompanionTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = pathlib.Path(self.tmp.name)
        self.src = self.root / "original.hosts"
        self.allow = self.root / "allowlist.txt"
        self.dst = self.root / "corrected.hosts"
        self.allow.write_bytes(b"# comment\nremove.example\nsecond.example\n")

    def run_cli(self, *args, ok=True):
        result = subprocess.run([sys.executable, str(SCRIPT), str(self.src),
                                 "--allowlist", str(self.allow), *map(str, args)],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode == 0, ok, result.stdout + result.stderr)
        return result

    def test_exact_mixed_alias_and_annotations(self):
        source = (b"0.0.0.0 remove.example\n"
                  b"0.0.0.0 keeper.example REMOVE.EXAMPLE. second.example\tkeep2.example # comment\r\n"
                  b"127.0.0.1 remove.example # keep annotation\n"
                  b":: second.example\n"
                  b"::1 localhost remove.example\n"
                  b"192.0.2.4 remove.example\n"
                  b"0.0.0.0 remove.example.evil.example other.example\n"
                  b"# remove.example\n"
                  b"0.0.0.0 final.example")
        expected = (b"0.0.0.0 keeper.example\tkeep2.example # comment\r\n"
                    b"# keep annotation\n"
                    b"::1 localhost\n"
                    b"192.0.2.4 remove.example\n"
                    b"0.0.0.0 remove.example.evil.example other.example\n"
                    b"# remove.example\n"
                    b"0.0.0.0 final.example")
        self.src.write_bytes(source)
        out = self.run_cli("--output", self.dst)
        self.assertIn("remove.example: 4", out.stdout)
        self.assertIn("second.example: 2", out.stdout)
        self.assertEqual(source, self.src.read_bytes())
        self.assertEqual(expected, self.dst.read_bytes())
        self.run_cli("--verify", self.dst)

    def test_example_has_exact_four_names(self):
        self.allow.write_bytes(SCRIPT.with_name("allowlist.example.txt").read_bytes())
        domains = (b"firebaselogging-pa.googleapis.com", b"mobile-collector.newrelic.com",
                   b"api3.siftscience.com", b"sdk.hansel.io")
        self.src.write_bytes(b"".join(b"0.0.0.0 " + d + b"\n" for d in domains)
                             + b"0.0.0.0 unrelated.example\n")
        self.run_cli("--output", self.dst)
        self.assertEqual(b"0.0.0.0 unrelated.example\n", self.dst.read_bytes())

    def test_existing_output_and_same_input_refused(self):
        self.src.write_bytes(b"# original\n")
        self.dst.write_bytes(b"existing bytes\n")
        self.run_cli("--output", self.dst, ok=False)
        self.assertEqual(b"existing bytes\n", self.dst.read_bytes())
        self.run_cli("--output", self.src, ok=False)
        self.assertEqual(b"# original\n", self.src.read_bytes())
        self.run_cli("--output", self.allow, ok=False)

    def test_wildcard_ip_and_localhost_rejected_without_output(self):
        self.src.write_bytes(b"0.0.0.0 remove.example\n")
        for value in (b"*.example.com", b"127.0.0.1", b"localhost", b"thing.local",
                      b"remove.example second.example", b"", b"a..b"):
            with self.subTest(value=value):
                self.allow.write_bytes(value + b"\n")
                self.run_cli("--output", self.dst, ok=False)
                self.assertFalse(self.dst.exists())

    def test_no_change_and_candidate_tamper(self):
        source = b"# arbitrary non-UTF8 comment \xff\r\n0.0.0.0 keep.example\n"
        self.src.write_bytes(source)
        out = self.run_cli("--output", self.dst)
        self.assertEqual(source, self.dst.read_bytes())
        self.assertIn("remove.example: 0", out.stdout)
        self.dst.write_bytes(source + b"0.0.0.0 tampered.example\n")
        self.run_cli("--verify", self.dst, ok=False)
        self.assertEqual(source, self.src.read_bytes())


if __name__ == "__main__":
    unittest.main()
