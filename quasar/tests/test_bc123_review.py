import importlib.util
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location(
    "bc123_review", Path(__file__).parents[1] / "scripts/review-bc123-device.py")
review = importlib.util.module_from_spec(spec)
spec.loader.exec_module(review)


class NativeReadbackReviewTests(unittest.TestCase):
    def result(self, name="bc1", variant="tight", status="PASS", wrong=0, guards=0, oracle="stock", stock=False):
        device = "Samsung Xclipse 940" if stock else "Quasar Xclipse 940 MAGELLAN"
        return (f'device="{device}" api=1.3.304\n' + "bcn_queries=PASS format=" + name + "\n"
                f"bcn_pattern={status} format={name} variant={variant} size=1x1 wrong={wrong} "
                f"exact_diff=0 max_delta=0 tolerance=0 guard_violations={guards} first=0 "
                f"oracle={oracle} gpu_tested=1 game_tested=0\n")

    def test_native_cpu_failure_does_not_replace_stock_comparison(self):
        log = self.result(status="FAIL", wrong=1, oracle="cpu", stock=True)
        self.assertEqual(review.inspect_result(log, b"\x01\x02\x03\xff", "bc1", "tight", stock=True)["wrong"], 1)
        with self.assertRaisesRegex(ValueError, "reference"):
            review.inspect_result(self.result(status="FAIL", wrong=1, oracle="cpu"),
                                  b"\x01\x02\x03\xff", "bc1", "tight")

    def test_two_stock_runs_cannot_pass_as_a_driver_comparison(self):
        with self.assertRaisesRegex(ValueError, "identity"):
            review.inspect_result(self.result(stock=True), b"\x01\x02\x03\xff", "bc1", "tight")

    def test_wrapper_requires_its_explicit_quasar_identity(self):
        log = self.result().replace('Quasar Xclipse 940 MAGELLAN', 'Wrapper(Quasar Xclipse 940 MAGELLAN)')
        pixels = b"\x01\x02\x03\xff"
        with self.assertRaisesRegex(ValueError, 'identity'):
            review.inspect_result(log, pixels, 'bc1', 'tight')
        self.assertEqual(review.inspect_result(log, pixels, 'bc1', 'tight', wrapper=True)['status'], 'PASS')
        with self.assertRaisesRegex(ValueError, 'identity'):
            review.inspect_result(log.replace('Wrapper(Quasar', 'Wrapper(Samsung'), pixels, 'bc1', 'tight', wrapper=True)
        with self.assertRaisesRegex(ValueError, 'Conflicting'):
            review.inspect_result(log, pixels, 'bc1', 'tight', stock=True, wrapper=True)

    def test_exact_reference_is_required(self):
        for log in (self.result(status="FAIL"), self.result(wrong=1), self.result(oracle="cpu")):
            with self.subTest(log=log), self.assertRaisesRegex(ValueError, "reference"):
                review.inspect_result(log, b"\x01\x02\x03\xff", "bc1", "tight")

    def test_incomplete_or_wrong_readbacks_are_rejected(self):
        for log, pixels in ((self.result().replace("bcn_queries=PASS", "bcn_queries=FAIL"), b"1234"),
                            (self.result(), b"123"), (self.result(name="bc2"), b"1234"),
                            (self.result(guards=1), b"1234")):
            with self.subTest(log=log), self.assertRaises(ValueError):
                review.inspect_result(log, pixels, "bc1", "tight")

    def test_point_alpha_contracts(self):
        for name, alpha in (("bc1rgb", 0), ("bc1rgbs", 0), ("bc1", 128), ("bc1s", 128),
                            ("bc2", 16), ("bc2s", 16)):
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "alpha"):
                review.inspect_result(self.result(name=name), bytes([1, 2, 3, alpha]), name, "tight")

    def test_filtering_and_swizzle_do_not_require_point_alpha_quantization(self):
        for variant in ("linear", "mipfilter", "alpha-blend", "gather-swizzle", "swizzle"):
            with self.subTest(variant=variant):
                self.assertEqual(review.inspect_result(self.result(variant=variant), b"\x01\x02\x03\x80",
                                                       "bc1", variant)["status"], "PASS")


if __name__ == "__main__":
    unittest.main()
