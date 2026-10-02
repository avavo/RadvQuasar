import importlib.util
import tempfile
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("layout_verify", Path(__file__).parents[1] / "scripts" / "verify-image-layout.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class LayoutVerifierTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        (self.root / "exits.txt").write_text("".join(f"{name} exit=0\n" for name in module.CASES))
        for name, count in module.CASES.items():
            log = 'device="Wrapper(Quasar)"\nInsert instance layer "VK_LAYER_BCN_BCnLayer"\n'
            log += "LAYOUT path=sample wrong=0 first=0\n" * count
            log += f"image_layout_probe=PASS case={name} checked={count} skipped=0 wrong=0 guard_violations=0 gpu_tested=1 game_tested=0\n"
            (self.root / f"{name}.log").write_text(log)
            for phase in ("before", "after"):
                (self.root / f"{name}.gpu-{phase}.txt").write_text('"GTO_S":"213","GPF_S":"0",\n')

    def mutate_log(self, old, new):
        path = self.root / "optimal_rgba.log"
        path.write_text(path.read_text().replace(old, new, 1))

    def test_complete(self):
        result = module.verify_matrix(self.root, True)
        self.assertEqual(result["readbacks"], 89)
        self.assertEqual(result["game_tested"], 0)

    def test_missing_case(self):
        (self.root / "exits.txt").write_text("optimal_rgba exit=0\n")
        with self.assertRaises(ValueError): module.verify_matrix(self.root)

    def test_hidden_bad_pixel(self):
        self.mutate_log("wrong=0 first", "wrong=1 first")
        with self.assertRaises(ValueError): module.verify_matrix(self.root)

    def test_hidden_guard_failure(self):
        self.mutate_log('device=', 'GUARDS guard_violations=1\ndevice=')
        with self.assertRaises(ValueError): module.verify_matrix(self.root)

    def test_timeout(self):
        (self.root / "optimal_rgba.gpu-after.txt").write_text('"GTO_S":"214","GPF_S":"0",\n')
        with self.assertRaises(ValueError): module.verify_matrix(self.root)

    def test_missing_readback(self):
        self.mutate_log("LAYOUT path=sample wrong=0 first=0\n", "")
        with self.assertRaises(ValueError): module.verify_matrix(self.root)

    def test_wrapper_not_activated(self):
        self.mutate_log('Insert instance layer "VK_LAYER_BCN_BCnLayer"', "")
        with self.assertRaises(ValueError): module.verify_matrix(self.root, True)


if __name__ == "__main__":
    unittest.main()
