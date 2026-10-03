import importlib.util
import tempfile
import unittest
from pathlib import Path


SPEC = importlib.util.spec_from_file_location("repository_audit", Path(__file__).parents[1] / "scripts/repository-audit.py")
AUDIT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(AUDIT)


class RepositoryAuditTests(unittest.TestCase):
    def test_inline_and_reference_links(self):
        self.assertEqual(AUDIT.markdown_targets('[a](b.md)\n[x]: <with space.md> "title"'),
                         ["b.md", "with space.md"])

    def test_ignores_code(self):
        self.assertEqual(AUDIT.markdown_targets('`[a](bad)`\n```sh\n[a](bad)\n```\n[a](ok)'), ["ok"])

    def test_external_and_anchor(self):
        for target in ("https://example.com/a", "codex://review?a=b", "#section", "C:/local/file.md"):
            self.assertIsNone(AUDIT.local_target(Path.cwd(), "docs/a.md", target))

    def test_relative_encoded_target(self):
        root = Path.cwd()
        self.assertEqual(AUDIT.local_target(root, "docs/a.md", "../quasar/a%20b.md#section"),
                         (root / "quasar/a b.md").resolve())

    def test_repository_absolute_target(self):
        root = Path.cwd()
        self.assertEqual(AUDIT.local_target(root, "docs/a.md", "/quasar/src/a.c:12"),
                         (root / "quasar/src/a.c").resolve())

    def test_preserves_missing_links(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "README.md").write_text('[missing](lost.md)\n[exists](README.md)', encoding="utf-8")
            count, broken = AUDIT.broken_links(root, ["README.md"])
            self.assertEqual(count, 2)
            self.assertEqual(broken, [{"document": "README.md", "target": "lost.md"}])


if __name__ == "__main__":
    unittest.main()
