import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
REPORT = ROOT / 'data/devices/SM-S926B/2026-09-07-pipeline-01'

class PipelineEvidence(unittest.TestCase):
    def test_ownership_and_effect(self):
        log = (REPORT/'pipeline.log').read_text()
        self.assertIn('pipeline_create rc=0 gpu_opened=0', log)
        for i, value in [(0,'13579c21'), (1,'2468ad22')]:
            self.assertIn(f'pipeline_call={i} source_overwritten=1', log)
            self.assertIn(f'pipeline_result={i} rc=0 fence=1 verified=1 readback={value} closed=1', log)
        self.assertEqual(log.count('changed_words=1 bad_guards=0'), 2)
        self.assertEqual(log.count('fault_count=0'), 6)

    def test_rejection_and_control(self):
        log = (REPORT/'pipeline.log').read_text()
        before = log.split('pipeline_call=0')[0]
        self.assertIn('pipeline_binding_rejected set=0 binding=1 range=65536 gpu_opened=0 rc=-95', before)
        self.assertNotIn('op=INFO', before)
        self.assertIn('pipeline_result=2 rc=0 fence=1 verified=0 readback=cafedead closed=1', log)
        self.assertIn('no_dispatch_control=PASS', log)
        self.assertIn('pipeline_destroyed=1 result=PASS', log)

    def test_provenance(self):
        for p in REPORT.glob('*.json'):
            record=json.loads(p.read_text(encoding='utf-8-sig'))
            if 'logSha256' in record:
                self.assertEqual(hashlib.sha256(p.with_suffix('.log').read_bytes()).hexdigest(), record['logSha256'].lower())
        build=ROOT/'archive/radv-xclipse940/build-pipeline-20260907-01'
        manifest=json.loads((build/'build-manifest.json').read_text(encoding='utf-8-sig'))
        digest=hashlib.sha256((build/'sgpu-pipeline-client').read_bytes()).hexdigest()
        self.assertEqual(digest,manifest['artifact']['Hash'].lower())
        self.assertIn(digest,(REPORT/'identity.log').read_text())
