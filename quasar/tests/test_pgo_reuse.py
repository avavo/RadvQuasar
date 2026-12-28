"""Host tests for exact PGO training and reuse verification."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from pgo_profile import verify_training


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class TrainingVerificationTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        root = Path(self.tmp.name)
        self.profile = root / "profile"
        self.source = root / "source"
        self.report = root / "training.json"
        self.reuse = root / "compatibility.json"
        self.profile.write_bytes(b"trained counters")
        self.source.write_bytes(b"original source")
        self.data = {"profileSha256": digest(self.profile),
                     "sourceProfileSha256": digest(self.source),
                     "soc": "s5e9945", "scenes": [{"status": "DONE"}]}
        self.report.write_text(json.dumps(self.data), encoding="utf-8")

    def test_exact_source(self):
        self.assertEqual(verify_training(self.profile, self.report, self.source), self.data)

    def test_reuse_requires_exact_record(self):
        self.source.write_bytes(b"new source")
        with self.assertRaises(ValueError):
            verify_training(self.profile, self.report, self.source)
        record = {"sourceProfileSha256": digest(self.source),
                  "trainingSourceProfileSha256": self.data["sourceProfileSha256"],
                  "profileSha256": self.data["profileSha256"]}
        self.reuse.write_text(json.dumps(record), encoding="utf-8")
        self.assertEqual(verify_training(self.profile, self.report, self.source), self.data)
        self.source.write_bytes(b"another source")
        with self.assertRaises(ValueError):
            verify_training(self.profile, self.report, self.source)

    def test_versioned_reuse_record(self):
        self.source.write_bytes(b"new source")
        record = {"sourceProfileSha256": digest(self.source),
                  "trainingSourceProfileSha256": self.data["sourceProfileSha256"],
                  "profileSha256": self.data["profileSha256"]}
        (self.report.parent / "compatibility-v057.json").write_text(json.dumps(record), encoding="utf-8")
        self.assertEqual(verify_training(self.profile, self.report, self.source), self.data)

    def test_profile_mismatch(self):
        self.profile.write_bytes(b"changed counters")
        with self.assertRaises(ValueError):
            verify_training(self.profile, self.report, self.source)

    def test_no_successful_training(self):
        self.data["scenes"] = [{"status": "FAIL"}]
        self.report.write_text(json.dumps(self.data), encoding="utf-8")
        with self.assertRaises(ValueError):
            verify_training(self.profile, self.report, self.source)


if __name__ == "__main__":
    unittest.main()
