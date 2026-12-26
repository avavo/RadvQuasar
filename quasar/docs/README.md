# Quasar module technical references

The active source is Mesa 27.0.0-devel. The v0.4.9AP source profile remains the
baseline for the experimental BC7 integration; the newest packaged A55 candidate
is v0.4.9AV. Its Pokémon Legends: Z-A and Resident Evil Village scope and open
device-validation items are recorded in the [AV candidate report](v049av-pokemon-re8-a55-20261221.md).
Build/device scopes and open issues are summarized in the
[current project status](../../docs/status/STATUS.md). The December
[RDR2 review](../../docs/investigations/rdr2-reinicio-jim-20261212.md) and
[DXVK/VKD3D device probes](../../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md)
supersede older October game/compatibility summaries where applicable.

These pages describe implementation contracts; dated test reports remain in
`data/devices/` and `archive/documentation/`. Historical results are tied to
their exact package and should not be transferred to current builds.

| Area | Documents |
| --- | --- |
| Latest A55 candidate | [v0.4.9AV — Pokémon and RE Village](v049av-pokemon-re8-a55-20261221.md) |
| Compute and limits | [Matrix](compute-matrix.md), [NIR](nir-acceptance.md), [ABI](radv-quasar-abi.md), [design](DESIGN.md) |
| Graphics and compatibility | [Evidence](graphics-evidence.md), [DXVK](dxvk-compatibility.md), [register layout](register-layout-audit-20260927.md) |
| Vulkan extensions | [Counts and contracts](vulkan-extensions.md), [20-item review and Wrapper](vulkan-extension-expansion.md) |
| 14 October parity | [Extensions, queues, Samsung protection and BCn](../radv-integration/magellan-quasar4-parity/README.md) |
| Experimental VK_QUASAR (four implemented) | [SDK and contract](../extensions/README.md), [candidate/tests](../radv-integration/magellan-quasar-hints/README.md), [original proposal](vk-quasar-performance-proposal.md) |
| 0.2.5 geometry (historical) | [0025](../radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md), [geom2 closure](../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md) |
| Device identity | [Evidence summary](EVIDENCE.md), [Xclipse names](xclipse-naming.md) |
| Received source review | [p71e](p71e-source-review-20261001.md), [collaborator hang](gpu-hang-hipotesis-20261003.md) |
| Cuphead 0.2.3 | [Investigation](../../docs/investigations/cuphead-0.2.3/README.md), [0024](../radv-integration/mesa-26.3-devel/wrapper-driver-id-20261003/README.md) |
| Historical Level 2 | [29 September session](level2-20260929/README.md) |
| Older bring-up | [Module archive](../../archive/documentation/module/) |

`level2-20260929/tools/` contains probes consumed by current builds; these
paths were not moved as if they were only obsolete text. The single active
roadmap is at the [repository root](../../ROADMAP.md).
