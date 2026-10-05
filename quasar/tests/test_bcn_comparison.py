import importlib.util
import tempfile
import unittest
from pathlib import Path


SPEC = importlib.util.spec_from_file_location(
    "bcn_comparison", Path(__file__).parents[1] / "scripts/compare-bcn-hardening.py")
BCN = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(BCN)
COUNTERS = b'"GHG_S":"1","GPF_S":"1","GTO_S":"0","GCF_S":"0","GRH_S":"0","GRF_S":"0",\n'


class BcnComparisonTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.directory = Path(self.temporary.name)
        self.addCleanup(self.temporary.cleanup)
        self.make_case()

    def make_case(self, name="bc1rgb", pixel=b"\x10\x20\x30\xff", query="PASS", guard=0):
        (self.directory / "probe.log").write_text(
            "Loading layer library /private/production-layer/./libbcn_layer.so\n"
            f"bcn_queries={query}\n"
            f"bcn_pattern=FAIL format={name} variant=tiny size=1x1 wrong=1 "
            f"exact_diff=1 max_delta=2 tolerance=1 guard_violations={guard}\n", encoding="utf-8")
        (self.directory / "gpu-before.txt").write_bytes(COUNTERS)
        (self.directory / "gpu-after.txt").write_bytes(COUNTERS)
        (self.directory / f"{name}-tiny.rgba").write_bytes(pixel)

    def inspect(self, name="bc1rgb"):
        return BCN.inspect_case(self.directory, name, "tiny", "production-layer")

    def test_native_cpu_difference_requires_later_stock_comparison(self):
        self.assertEqual(self.inspect(), b"\x10\x20\x30\xff")

    def test_guards_are_never_ignored(self):
        self.make_case(guard=1)
        with self.assertRaisesRegex(ValueError, "guard"):
            self.inspect()

    def test_counter_change(self):
        (self.directory / "gpu-after.txt").write_bytes(COUNTERS.replace(b'"GTO_S":"0"', b'"GTO_S":"1"'))
        with self.assertRaisesRegex(ValueError, "counter"):
            self.inspect()

    def test_wrong_layer(self):
        with self.assertRaisesRegex(ValueError, "isolated"):
            BCN.inspect_case(self.directory, "bc1rgb", "tiny", "layer")

    def test_query_failure(self):
        self.make_case(query="FAIL")
        with self.assertRaisesRegex(ValueError, "query"):
            self.inspect()

    def test_truncated_readback(self):
        self.make_case(pixel=b"\x10\x20")
        with self.assertRaisesRegex(ValueError, "size"):
            self.inspect()

    def test_rgb_alpha(self):
        self.make_case(pixel=b"\x10\x20\x30\x00")
        with self.assertRaisesRegex(ValueError, "opaque"):
            self.inspect()

    def test_bc1_rgba_alpha(self):
        self.make_case(name="bc1", pixel=b"\x10\x20\x30\x80")
        with self.assertRaisesRegex(ValueError, "binary"):
            self.inspect("bc1")

    def test_bc2_alpha(self):
        self.make_case(name="bc2", pixel=b"\x10\x20\x30\x10")
        with self.assertRaisesRegex(ValueError, "explicit"):
            self.inspect("bc2")

    def test_emulated_oracle_failure(self):
        self.make_case(name="bc7")
        with self.assertRaisesRegex(ValueError, "Oracle"):
            self.inspect("bc7")


if __name__ == "__main__":
    unittest.main()
