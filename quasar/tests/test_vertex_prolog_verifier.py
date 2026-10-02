import importlib.util
import tempfile
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("vertex_verifier", Path(__file__).parents[1] / "scripts/verify-vertex-prolog.py")
verifier = importlib.util.module_from_spec(spec)
spec.loader.exec_module(verifier)


class VertexVerifierTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.log = Path(self.temporary.name) / "dynamic-aligned.log"
        self.counters = '"GTO_S":"214","GPF_S":"0"'
        self.log.with_suffix(".gpu-before.txt").write_text(self.counters)
        self.log.with_suffix(".gpu-after.txt").write_text(self.counters)
        self.good = "".join(
            f"vertex_stall=PASS dynamic=1 library=0 unaligned=0 draws={draws} wrong=0 guard_violations=0 first=0x00000000 gpu_tested=1 game_tested=0\n"
            for draws in (1, 512))
        self.log.write_text(self.good)

    def test_pass(self):
        self.assertEqual(verifier.check_log(self.log, "dynamic", 0, True), 2)

    def test_missing_stress(self):
        self.log.write_text(self.good.splitlines()[0])
        with self.assertRaises(ValueError): verifier.check_log(self.log, "dynamic", 0, True)

    def test_wrong_mode(self):
        with self.assertRaises(ValueError): verifier.check_log(self.log, "library", 0, True)

    def test_guard(self):
        self.log.write_text(self.good.replace("guard_violations=0", "guard_violations=1"))
        with self.assertRaises(ValueError): verifier.check_log(self.log, "dynamic", 0, True)

    def test_counter_increment(self):
        self.log.with_suffix(".gpu-after.txt").write_text(self.counters.replace("214", "215"))
        with self.assertRaises(ValueError): verifier.check_log(self.log, "dynamic", 0, True)

    def test_positive_control(self):
        self.log.write_text("vertex_stall=FAIL dynamic=1 library=0 unaligned=0 draws=1 wrong=16384 guard_violations=0 first=0xff000000 gpu_tested=1 game_tested=0\n")
        self.assertEqual(verifier.check_log(self.log, "dynamic", 0, False), 1)
        with self.assertRaises(ValueError): verifier.check_log(self.log, "dynamic", 0, True)


if __name__ == "__main__": unittest.main()
