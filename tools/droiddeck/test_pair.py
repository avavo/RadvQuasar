import json
from pathlib import Path
import struct
import tempfile
import unittest
import zipfile

from build import sha, validate_elf
from package import package


def elf(libc):
    header = bytearray(64)
    header[:6] = b"\x7fELF\x02\x01"
    struct.pack_into("<HH", header, 16, 3, 183)
    return bytes(header) + b"vk_icdGetInstanceProcAddr\0" + libc


class PairTest(unittest.TestCase):
    def test_abi_mismatch_rejected(self):
        with tempfile.TemporaryDirectory() as t:
            path = Path(t) / "driver.so"
            path.write_bytes(elf(b"libc.so\0"))
            validate_elf(path, "android")
            with self.assertRaises(ValueError):
                validate_elf(path, "linux")
            path.write_bytes(elf(b"libc.so.6\0GLIBC_2.31\0"))
            validate_elf(path, "linux")
            with self.assertRaises(ValueError):
                validate_elf(path, "android")

    def test_pair_layout_and_source_match(self):
        with tempfile.TemporaryDirectory() as t:
            root = Path(t)
            dirs = []
            for target, name, lib in (("android", "vulkan.quasar.so", b"libc.so\0"),
                                      ("linux", "libvulkan_radeon.so", b"libc.so.6\0GLIBC_2.31\0")):
                folder = root / target
                folder.mkdir()
                (folder / name).write_bytes(elf(lib))
                manifest = {"target": target, "sourceProfileSha256": "source",
                            "combinedProfileSha256": "profile", "librarySha256": sha(folder / name)}
                (folder / "build-manifest.json").write_text(json.dumps(manifest), encoding="utf-8")
                dirs.append(folder)
            out = root / "pair.zip"
            package(*dirs, out)
            with zipfile.ZipFile(out) as z:
                self.assertIsNone(z.testzip())
                self.assertIn("android/vulkan.quasar.so", z.namelist())
                self.assertIn("linux/libvulkan_radeon.so", z.namelist())
                self.assertEqual(json.loads(z.read("manifest.json"))["drivers"]["linux"]["path"], "linux")
            m = dirs[1] / "build-manifest.json"
            data = json.loads(m.read_text(encoding="utf-8"))
            data["sourceProfileSha256"] = "different"
            m.write_text(json.dumps(data), encoding="utf-8")
            with self.assertRaises(ValueError):
                package(*dirs, out)


if __name__ == "__main__":
    unittest.main()
