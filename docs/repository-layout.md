# Repository layout

## Active source

- `mesa/`: complete upstream Mesa source plus the active Xclipse integration.
- `quasar/src/`, `quasar/include/`, `quasar/shaders/`: Quasar implementations.
- `quasar/scripts/`: build, source identity, package, and laboratory tooling.
- `quasar/tools/`, `quasar/tests/`: Android probes, host checks, and shaders.
- `quasar/radv-integration/vendored-*/`: immutable source identity manifests for
  dated releases. Historical patch-series profiles are retained separately.

The active build uses the [2 November source profile](../quasar/radv-integration/vendored-mesa-refresh-20261102/source.json) and vendored source directly. The obsolete external-source
`radv-xclipse` gitlink has been removed; no additional reference checkout is
required to build the current driver.

## Documentation and evidence

- `status/`: [current status](../status/STATUS.md),
  [port milestones](../status/PORT_STATUS.md), and
  [versions and legacy work](../status/VERSIONS.md).
- `docs/investigations/`: technical findings, including negative results.
- `docs/history/`, `docs/plans/`, `archive/`: dated history and earlier bring-up.
- `data/devices/*/*/public/`: reviewed and sanitized device evidence.
- `reports/audits/`: provenance decisions and their public supporting records.
- `packages/`: release metadata, installation notes, and public evidence links.

Build directories, raw captures, proprietary inputs, ZIPs, and local device
records stay ignored. Public derivatives identify their originals by hash.
Historical fixture paths and immutable package/source identities are preserved
for reproduction. See [CONTRIBUTING](../CONTRIBUTING.md) for publication policy.
