"""Check that command boundaries invalidate the push-constant register cache."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]

class PushConstantInvalidation(unittest.TestCase):
    def test_command_boundaries(self):
        source = (ROOT / "mesa/src/amd/vulkan/radv_cmd_buffer.c").read_text(encoding="utf-8")
        for name in ("radv_bind_shader", "radv_bind_rt_prolog", "radv_bind_compute_pipeline", "radv_bind_rt_pipeline",
                     "radv_update_graphics_push_constants_descriptors_state", "radv_invalidate_state",
                     "radv_CmdExecuteGeneratedCommandsEXT", "radv_CmdBindShadersEXT"):
            with self.subTest(name=name):
                start = source.index("\n" + name + "(")
                end = source.index("\n}", start)
                self.assertIn("quasar_push_constants_invalidate(", source[start:end])

    def test_meta_restore(self):
        source = (ROOT / "mesa/src/amd/vulkan/meta/radv_meta.c").read_text(encoding="utf-8")
        start = source.index("\nradv_meta_end(")
        end = source.index("\n}", start)
        self.assertIn("quasar_push_constants_invalidate(", source[start:end])

if __name__ == "__main__":
    unittest.main()
