# Vendored platform integration profile

This profile pins Mesa 26.3.0-devel at `3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf`
and the Quasar source used by the platform integration successor to v0.4.2.
The pipeline cache ABI is `quasar-mesa-port-contract-abi-v11`.

BCn view composition, storage-layout validation, per-region upload transactions,
device identification, queue context/power rules, draw overrides, memory-domain
selection and address bounds use the local Quasar modules. Android linear
imports and fence preparation use validated Quasar interfaces. Mesa entrypoints,
hardware constants, third-party format tables and historical provenance remain.
This is a behavioral reimplementation, not a clean-room or exclusive-authorship
certificate.

The manifest verifies 13,011 source inputs and requires the four retired BCn
files to remain absent. Historical profiles are immutable reproduction records;
they do not describe the current checkout after this change.

Use the [build instructions](../../BUILDING.md) with this directory's
`source.json`. Device results and package identity must identify the same
library hash before treating a build as validated.
