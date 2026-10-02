import importlib.util
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("vopd_verifier", ROOT / "quasar/scripts/verify-vopd-fix.py")
verifier = importlib.util.module_from_spec(spec)
spec.loader.exec_module(verifier)


class VopdEvidence(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        for name, text in (("before", "v_dual_mov_b32\nRESULT robust mode=2 null_image=0 wrong=32 guard_violations=0"),
                           ("control", "RESULT robust mode=2 null_image=0 wrong=0 guard_violations=0"),
                           ("after", "RESULT robust mode=2 null_image=0 wrong=0 guard_violations=0")):
            (self.root / name).write_text(text)
        for name, count in (("before-before.txt", 0), ("before-after.txt", 1),
                            ("control-after.txt", 1), ("after-after.txt", 1)):
            (self.root / name).write_text(f'"GTO_S":"{count}"\n')
        for mode in ("default", "wave64"):
            for case in verifier.CASES:
                text = f"RESULT wrong=0 guard_violations=0\ndxvk_probe case={case} status=PASS\n"
                if case == "robust_image":
                    text += "IMAGE_STORE texel=0 got=0x76543211 expected=0x76543211\n"
                    text += "IMAGE_STORE texel=1 got=0x76543212 expected=0x76543212\n"
                (self.root / f"{mode}-{case}.log").write_text(text)
                for suffix in ("before", "after"):
                    (self.root / f"{mode}-{case}.gpu-{suffix}.txt").write_text('"GTO_S":"0"\n')

    def verify(self):
        return verifier.verify(self.root / "before", self.root / "control", self.root / "after", self.root)

    def test_complete_evidence(self):
        self.assertEqual(len(self.verify()["cases"]), 14)

    def test_vopd_still_emitted_rejected(self):
        with (self.root / "after").open("a") as output:
            output.write("\nv_dual_mov_b32")
        with self.assertRaisesRegex(ValueError, "VOPD present"):
            self.verify()

    def test_timeout_rejected(self):
        (self.root / "default-robust_image.gpu-after.txt").write_text('"GTO_S":"1"\n')
        with self.assertRaisesRegex(ValueError, "GPU counters changed"):
            self.verify()

    def test_missing_image_store_rejected(self):
        path = self.root / "default-robust_image.log"
        path.write_text("RESULT wrong=0 guard_violations=0\ndxvk_probe case=robust_image status=PASS\n")
        with self.assertRaisesRegex(ValueError, "image-store"):
            self.verify()

    def test_baseline_does_not_reproduce_rejected(self):
        (self.root / "before").write_text("RESULT robust mode=2 null_image=0 wrong=0 guard_violations=0")
        with self.assertRaisesRegex(ValueError, "Baseline must reproduce"):
            self.verify()

    def test_baseline_without_timeout_rejected(self):
        (self.root / "before-after.txt").write_text('"GTO_S":"0"\n')
        with self.assertRaisesRegex(ValueError, "one GPU timeout"):
            self.verify()


if __name__ == "__main__":
    unittest.main()
