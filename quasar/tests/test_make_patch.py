import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


class MakePatchTests(unittest.TestCase):
    def test_mixed_windows_line_endings_only_emit_real_change(self):
        script = Path(__file__).parents[1] / "scripts" / "make-patch.py"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            base, changed = root / "base", root / "changed"
            base.mkdir()
            changed.mkdir()
            (base / "test.c").write_bytes(b"one\r\ntwo\r\nthree\r\n")
            (changed / "test.c").write_bytes(b"one\r\nnew\nthree\r\n")
            patch = subprocess.check_output([sys.executable, str(script), str(base), str(changed), "src", "test.c"])
        self.assertNotIn(b"\r", patch)
        self.assertIn(b"-two\n+new\n", patch)
        self.assertIn(b"@@ -1,3 +1,3 @@", patch)
        self.assertNotIn(b"-one", patch)


if __name__ == "__main__":
    unittest.main()
