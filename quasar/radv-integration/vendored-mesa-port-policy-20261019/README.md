# Port-policy candidate — 19 October 2026

Historical first-round profile. The current tree uses the
[second-round profile](../vendored-mesa-port-policy-r2-20261019/README.md).
Rebuilding this first round requires restoring its pinned inputs.

Derived from the delivered MM Memory r2 profile. [source.json](source.json)
pins 13,021 inputs: seven changed existing inputs and four additions, including
the new clear policy and host comparison harnesses. The parent manifest and
delivered ZIP are preserved.

The [implementation/review](../../../docs/investigations/port-policy-reimplementation-20261019.md)
records all 190 baseline contextual fragments. PM4, descriptor resource-level,
CMASK, blend, compute program address and linear-clear policies are local;
required bindings, upstream notices and historical provenance remain.

Host comparisons and the existing platform suite pass. The fresh 874-step
Android build produces stripped library SHA-256
`f79778204b538fbf6881ef9191f6c4d884a08e5adbb4b0c6f5b4fd5fe764d94b`.
[Build identity](../../../docs/reports/audits/quasar-port-policy-20261019/build.json).
Nine focused USB native runs pass on SM-S926B, with unchanged GPU fault
counters: parent/candidate clear, frontface, compute and image-memory controls,
plus candidate clear with the optimization disabled. All 11 clear cases
execute. [Native evidence](../../../docs/reports/audits/quasar-port-policy-20261019/native.json).
No game/FPS result or new release package is claimed. Use this profile explicitly with
`build-vendored-mesa.ps1`; defaults still select an older manifest.
