import importlib.util
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("memsync", Path(__file__).parents[1] / "scripts/memsync.py")
memsync = importlib.util.module_from_spec(spec)
spec.loader.exec_module(memsync)


class CapturePathsTests(unittest.TestCase):
    root = "/data/user/0/com.ludashi.benchmark/files/usr/tmp/"

    def blob(self, suffix="quasar-rdr2-diag3-123-999-bpmd.bin", size=12, expected=12, error=0):
        return f"QUASAR_DIAG BLOB pid=123 tag=bpmd bytes={size} expected={expected} errno={error} file={self.root}{suffix}\n"

    def test_new_and_old_versions(self):
        for version in ("diag3", "diag3-queueavail", "rdr2-diag3", "diag4-uf0"):
            path = f"{self.root}quasar-{version}-123.log"
            logs, _ = memsync.diagnostic_paths(f"READY version={version} pid=123 file={path}", "com.ludashi.benchmark")
            self.assertEqual(logs, [path])

    def test_valid_binary(self):
        _, blobs = memsync.diagnostic_paths(self.blob(), "com.ludashi.benchmark")
        self.assertEqual(list(blobs.values()), [12])

    def test_invalid_and_partial_binary_rejected(self):
        for text in (self.blob(error=5), self.blob(size=11), self.blob(size=0, expected=0),
                     self.blob(size=67108865, expected=67108865), self.blob("../quasar-rdr2-diag3-123-999-bpmd.bin"),
                     self.blob().replace("com.ludashi.benchmark", "com.other.app")):
            self.assertEqual(memsync.diagnostic_paths(text, "com.ludashi.benchmark")[1], {})


if __name__ == "__main__":
    unittest.main()
