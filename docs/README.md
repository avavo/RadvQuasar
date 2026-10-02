# Quasar — Documentation Index

The documentation is layered from platform and kernel foundations to execution, ISA, compiler, Vulkan, Android integration, security, and validation. The numbered chapters follow the investigation order in `ROADMAP.md`; they are not claims that every layer is already understood.

| Layer | Chapters |
| --- | --- |
| Scope and evidence | `00-project-scope.md`, `validation-and-evidence.md` |
| Platform and kernel | `01`–`13`, `25`, `28` |
| Execution and ISA | `14`–`19`, `26` |
| Vulkan and Android | `20`–`24` |
| Uncertainty and results | `27`, `29`, `current-status.md`; chapter `30` is a dated snapshot |

Every chapter should link to raw artifacts and experiment reports when a statement moves beyond the initial plan.

Read [`current-status.md`](current-status.md) first. The dated
[`30-current-status-2026-09-07.md`](30-current-status-2026-09-07.md) and earlier
“not demonstrated” wording are historical and retained as the reasoning trail.

Latest: [Cuphead diag1 fault, memory investigation and proven 0019 pool fix](../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).
Cuphead diag1 fails with syncobj timeout; visual corruption is constant.
Native BCn CPU crash fixed by 0019; game/visual fix still pending. Full diag2
ZIP sent to phone. Production 19/102, diagnostic 19+1/107 replay PASS.

Earlier app evidence: [Winlator Ludashi Cuphead/GTA A/B, screenshots and captured logs](../data/devices/SM-S926B/2026-10-01-winlator-games-05/RESULTS.md).
Two APIs/bitness reach rendering but fail on Quasar 0018.

Latest GTA diagnostic: [diag1 evidence and collection](../data/devices/SM-S926B/2026-10-01-gta-diag1-04/RESULTS.md).
Opaque/off also failed on 0018; the separate diagnostic package records
the first instrumented failure. CPU logger/collector pass on the S926B;
Cuphead diagnostic execution was subsequently captured above; GTA diagnostic
execution remains pending, not a claimed fix.

The [p71e / 0017 source review](../quasar/docs/p71e-source-review-20261001.md)
consolidates the SM-S721B x86 performance result, its attribution to the
ported memory fix, implementation differences and pending SM-S926B game validation.

The repository also publishes the **5 dois meios** plan in `artifacts/PLANO_Xclipse_Open_940.pdf` and the separate technical `artifacts/RAMIFICACAO_Xclipse_Open_940.pdf`. The second PDF contains only the mapped Xclipse/kernel/GPU/firmware/DRM/Vulkan/OpenCL structure; it is not the repository directory tree.
