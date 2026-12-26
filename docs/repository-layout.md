# Repository layout

## Source and builds

- `mesa/` contains the vendored Mesa tree and its Xclipse integration.
- `quasar/src/`, `quasar/include/` and `quasar/shaders/` contain project modules.
- `quasar/scripts/`, `quasar/tools/` and `quasar/tests/` contain build tools and tests.
- `quasar/radv-integration/` records source profiles and historical patch series.
- `dist/` contains the current packaged release.

## Documentation and records

- `docs/status/` contains the current status, milestones and version history.
- `docs/investigations/` contains technical reviews and issue analysis.
- `docs/reports/` contains dated reports and audits.
- `docs/provenance/` contains source inventories and license reviews.
- `docs/architecture/`, `docs/history/` and `docs/plans/` contain design records.
- `data/devices/` contains device-specific evidence. `evidence/` contains older raw captures.
- `archive/` preserves historical snapshots. `references/` holds external references.
- `packages/` contains historical package metadata and installation notes.

Raw captures and vendor material require separate redistribution review. The
public copy excludes unreviewed material. Historical results apply only to the
builds identified in their records.
