#!/usr/bin/env python3
"""Verify the trained profile and any exact-source reuse record."""
import argparse
import json
from pathlib import Path
from pgo_profile import verify_training

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--profile", type=Path, required=True)
parser.add_argument("--report", type=Path, required=True)
parser.add_argument("--source-profile", type=Path, required=True)
args = parser.parse_args()
data = verify_training(args.profile, args.report, args.source_profile)
print(json.dumps({"pgo": "PASS", "trainingSourceProfileSha256": data["sourceProfileSha256"]}))
