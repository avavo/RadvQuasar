# Mesa 26.3-devel — série Quasar/Xclipse 940

Série histórica. O fonte ativo está em [MAGELLAN 940](../magellan-940/README.md), aplicado diretamente à base oficial.


**Perfil ativo: [perf-restored](../../../packages/quasar940-adrenotools/perf-restored/README.md)**,
definido em [active-profile.json](active-profile.json): 0001–0029 + 0033–0039,
sem 0030–0032 e sem addons. Desempenho recolocado por pedido explícito do
usuário. Replay 36/113 (`--profile perf-restored`) e build Android PASS;
Cuphead título/tutorial limpos capturados e gameplay correto relatado.
Validação ampla/culpado individual OPEN; 0024/ID e 0039/nome preservados.
Rollback29 FAIL visual relatado; demais composições abaixo são histórico.
Não houve reescrita do histórico Git.

**Candidato extensions250-r1:** extensions250 +
[0045 BC4–BC7 em Properties2/3 sob o Wrapper](wrapper-bc-features-20261009/README.md).
Replay `--profile extensions250-r1`: 42 patches/121 arquivos PASS. RE2 abre; texturas
BC4–BC7 dependem da camada BCn do launcher.

**Candidato separado extensions250:** extensions3 +
[0043 memória/descriptors](extensions-memory-20261006/README.md) +
[0044 lote 250](extensions-batch250-20261006/README.md).
Replay `--profile extensions250`: 41 patches/121 arquivos PASS; ICD 250
medido no S926B (Wrapper 227), sondas GPU PASS; jogos pendentes.
[Resultados](../../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-250/RESULTS.md).

**Candidato separado extensions3:** perf-restored +
[0040 debug-marker](extensions-debug-marker-20261006/README.md),
[0041 pipeline-properties](extensions-pipeline-properties-20261006/README.md),
[0042 alias NV barycentric](extensions-barycentric-20261006/README.md).
Replay `--profile extensions3`:39 patches/114 arquivos PASS; 0030–0032
excluídos. Não usar `--through 42`. Enumeração ICD226/API1.4.363 e provas
API/GPU específicas; Wrapper final/readbacks/Cuphead pendentes.
Default consolidado22 e perfil ativo perf-restored permanecem inalterados.
[Provas e limites](../../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/RESULTS.md).

Base exata: `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, Mesa
`26.3.0-devel`, não uma tag de release. Atualizado em 2026-10-06.

**Candidato histórico perf6-r2 (desativado):** 0001–0039, replay **39/114 PASS** (`--through 39`).
[0039](wrapper-device-name-20261006/README.md) acrescenta Xclipse 940 ao nome
para a camada BCn por nome encontrada no Winlator vanilla; 0024 preservado.
A/B BC3/core corrigido, 24 pares nativos exatos Samsung; **Cuphead/r2 FAIL visual**.
[Addon de captura de upload](cuphead-upload-20261006/README.md) é separado da
série de produção; não é patch 0040 nem um fix gráfico.

**Candidato perf6-r1:** 0001–0037 + [0038 ADPF lifecycle](adpf-lifecycle-20261006/README.md),
replay **38/114 PASS** (`--through 38`). [0033 ADPF](adpf-hints-20261006/README.md),
[0034 CPU](cpu-path-20261006/README.md), [0035 GPU](gpu-path-20261006/README.md),
[0036 ISA](compiler-isa-20261006/README.md), [0037 memória](memory-path-20261006/README.md).
Build e lifecycle C/mocked ADPF no S926B PASS; serviço real/GPU/jogos/FPS
NOT TESTED na revisão. Default do verificador permanece 0001–0022.
O helper/runtime é limitado ao 940 pelo 0038. [Auditoria](../../../data/devices/SM-S926B/2026-10-06-perf6-audit-34/RESULTS.md).

Atualização 2026-10-05: [0032 ASTC experimental](bcn-astc-20261005/README.md)
aplica depois de 0031. Replay 32/110 e compilação host/Android PASS; sampling
nativo UNORM 940 depois passou 4/4; qualidade de jogo segue aberta. Default seguro não muda; BC6H/SNORM
mantêm fallback. Não inclui perf1, que reproduziu erro gfx no RDR2.

## Série consolidada: 0001–0022

Produção e addons são separados. 0020/0021 corrigem capacidades ACO;
0022 corrige as tabelas de formato do vertex prolog. O hang foi contornado e o glitch do Cuphead
corrigido pelos propostos 0023 e 0024, entregues juntos no
[visual5](../../../packages/quasar940-adrenotools/visual5/README.md).

- [0023 proposto](fix-hang-940-20261003/README.md): workaround recebido no
  merge, validado pelo colaborador em GTA SA/S721B e no Cuphead/S926B com o visual5
  (6 min sem DEVICE_LOST). Não está no verificador padrão; o replay do visual5 o inclui.
- [0024 proposto](wrapper-driver-id-20261003/README.md): driverID Samsung no 940 sob o
  Wrapper do Winlator, para a camada BCn e o Wrapper manterem BC1–BC3 nativos. Corrige o
  glitch do Cuphead com DXVK 2.x; validado no jogo com o visual5 (0022+0023+0024).
- [0025 proposto](geometry-ngg-only-20261004/README.md): geometria NGG/streamout,
  rings HS/GS, queries, wave32 e alinhamento LDS do 940. Pacote geom2 = visual5 + 0025 revisado;
  DXVK 9/9, geometria 10/10, 220/220 Quasar 0019, jogos locais NOT TESTED nesta rodada.
  Dois streams e tess+GS grande corrigidos; wave64 não é fallback seguro.
- [visual1](cuphead-visual1-20261003/README.md)–[visual4](cuphead-visual4-20261003/README.md):
  diagnósticos da bisseção do Cuphead sobre 22+diag6, já concluída; substituídos pelo
  visual5.
- [diag6](memsync-diag6-20261002/README.md): base diagnóstica, não fix isolado.
- diag7/8: controles históricos de hang, fora da milestone Cuphead visual.

Estado completo: [investigação Cuphead](../../../docs/investigations/cuphead-0.2.3/README.md).
Snapshot antigo deste guia em [archive](../../../archive/documentation/module/mesa-series-through-2026-10-02.md).

Apply in this order to a clean checkout of the base commit. Each folder's
README has the evidence; the "Status" column is the classification recorded
there, on the device named.

| # | File | What it does | Status |
| --- | --- | --- | --- |
| 0001 | [`0001-xclipse940-quasar.patch`](0001-xclipse940-quasar.patch) | Combined Xclipse platform/winsys/compiler port + Quasar hook (88 paths) | P5 compute PROVEN on SM-S926B |
| 0002 | [`p63-in-progress-20260922/0002-p63-ctxinit940-BREAKTHROUGH.patch`](p63-in-progress-20260922/0002-p63-ctxinit940-BREAKTHROUGH.patch) **+ copy `p63-in-progress-20260922/radv_xclipse_ctxinit_940.h` to `src/amd/vulkan/`** | 624-register context-init table (MGFX `CLEAR_STATE` is a no-op) | PROVEN (P6.3) |
| 0003 | [`p65-colorexp-fix-20260923/`](p65-colorexp-fix-20260923/) | EXP bits 20+21 knob (`RADV_XCLIPSE_COLOREXP_BITS`) | **Superseded**: it forced B=0/A=1 (P6.9f); default is 0 since 0013 |
| 0004 | [`p66-descgfxlevel-fix-20260923/`](p66-descgfxlevel-fix-20260923/) | Texture descriptor FORMAT/MIP placement by `desc_gfx_level` | PROVEN (P6.6) |
| 0005 | [`quasar-device-name-20260923/`](quasar-device-name-20260923/) | `deviceName` = `Quasar <chip> Mesa <version>` | — |
| 0006 | [`p67-rasterizer-variability-20260923/`](p67-rasterizer-variability-20260923/) | Three P6.7 diagnostic knobs, all off | Diagnostic only |
| 0007 | [`p69-cachepolicy-fix-20260924/`](p69-cachepolicy-fix-20260924/) | `CB_RMI_GL2_CACHE_CONTROL` by `desc_gfx_level` (two changes) + `RADV_XCLIPSE_PS_PARTIAL_FLUSH` (off) | Value change correct; bit-position change was a regression, **undone by 0016** |
| 0008 | [`p69c-register-layout-20260927/`](p69c-register-layout-20260927/) | +8 ctx-init entries: Samsung `CVC_*` block + `PA_SC_TILE_STEERING_OVERRIDE` | PROVEN on SM-S721B (cause of P6.7–P6.9 variability) |
| 0009 | same folder | Knobs `CVCINIT`, `RSRC4GS`, `RMILAYOUT` | `RSRC4GS` still off; `RMILAYOUT` default since 0016 |
| 0010 | same folder | `CVCINIT` on by default | PROVEN 50/50 on SM-S721B |
| 0011 | same folder | Graphics preamble PM4 buffer sized for the table (689-dword heap overflow since P6.3) | PROVEN (malloc_debug clean) |
| 0012 | same folder | 16-bit ABGR color exports as `32_ABGR` on the 940 | PROVEN, then refined by 0013 |
| 0013 | [`p70-level1-20260927/`](p70-level1-20260927/) | Level 1: nine fixes (MGFX DB runs, alpha, NGG culling off, FP16 export 4×f32 + bit 23, VGPR banks, no FMASK, Samsung `CB_COLOR_ATTRIB`, A2C, D16 bias) + caps aligned to stock | PROVEN on SM-S721B: 210/220 scene results identical to stock |
| 0014 | [`p71-level2-20260929/0014-p71-devicelocal-gtt-heap.patch`](p71-level2-20260929/0014-p71-devicelocal-gtt-heap.patch) | GTT-only heap labelled `DEVICE_LOCAL` (WSI needed it) | PROVEN: on screen in GameNative. **Apply with `--recount`** (see below) |
| 0015 | [`p71-level2-20260929/0015-p71b-honest-bc-feature.patch`](p71-level2-20260929/0015-p71b-honest-bc-feature.patch) | `textureCompressionBC` follows `emulate_bc` (off; `RADV_XCLIPSE_BC_EMULATION=1` enables) | PROVEN: 220/220 vs p71a |
| 0016 | [`rmilayout-default-20261001/`](rmilayout-default-20261001/README.md) | `CB_RMI_GL2_CACHE_CONTROL` in the 940's layout by default (`0x00800040`, as stock); `RADV_XCLIPSE_RMILAYOUT=11` restores 0007 | PROVEN on SM-S926B: register equals stock, Level 1 220/220 vs 0015, compute unchanged |
| 0017 | [`p71f-memory-policy-20261001/`](p71f-memory-policy-20261001/README.md) | Reconstruct p71e foreign DMA_BUF / host-visible AHB policy, preserve opaque and 0016/RMILAYOUT | PROVEN API/GPU/regressions on SM-S926B; 32-bit game FPS NOT TESTED |
| 0018 | [`gta-import-va32-20261001/`](gta-import-va32-20261001/README.md) | Preserve selected 32-bit GPU VA window on FD imports on 940; reject bad high32 before mapping | PROVEN native descriptor heap; regressions preserved. GTA still FAIL with descriptorBuffer=1 and =0 |
| 0019 | [`descriptor-pool-exhaustion-20261001/`](descriptor-pool-exhaustion-20261001/README.md) | Correct pool exhaustion reporting, failure cleanup and arena size | PROVEN native pool and installed Wrapper/BCn on S926B; 220/220 vs 0018; not a game/visual fix |
| 0020 | [`vopd-capability-20261002/`](vopd-capability-20261002/README.md) | Honor `has_vopd` in the ACO scheduler | PROVEN native compute/image on SM-S926B; 220/220 preserved; later Cuphead TESTED / FAIL, GTA NOT TESTED |
| 0021 | [`delay-capability-20261002/`](delay-capability-20261002/README.md) | Honor `no_delay_alu` in both ACO delay passes | Native emission/regressions PROVEN on SM-S926B; Cuphead TESTED / FAIL, GTA NOT TESTED |
| 0022 | [`vertex-prolog-desc-20261002/`](vertex-prolog-desc-20261002/README.md) | Vertex-prolog format tables by desc_gfx_level, dynamic and static/GPL paths | Native A/B PROVEN on SM-S926B, 220/220 preserved; Cuphead TESTED / FAIL without diag6 |

`p63-in-progress-20260922/0001-p63-experiments-as-found.patch` is a historical
record of an uncommitted tree, **not** part of the series: `0002` already
contains its hunks and does not apply on top of it.

PR #4 also publishes the original p71e memory-policy source in
[`p71f-memory-policy-20261001/p71e-original-source.diff`](p71f-memory-policy-20261001/p71e-original-source.diff).
Its historical "0016" label is unrelated to our RMILAYOUT patch: it targets
0001–0015 and is **reference only**, not part of the current apply sequence.
The x86 performance gain is attributed to this fix ported in 0017; the
55–60 fps measurement used p71e on SM-S721B, not the 0017 package on SM-S926B.
[Source review and evidence scope](../../docs/p71e-source-review-20261001.md).

## How to apply

```sh
git -c advice.detachedHead=false checkout e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35
D=<path-to>/quasar/radv-integration/mesa-26.3-devel
git apply $D/0001-xclipse940-quasar.patch
git apply $D/p63-in-progress-20260922/0002-p63-ctxinit940-BREAKTHROUGH.patch
cp $D/p63-in-progress-20260922/radv_xclipse_ctxinit_940.h src/amd/vulkan/
git apply $D/p65-colorexp-fix-20260923/0003-p65-colorexp-fix.patch
git apply $D/p66-descgfxlevel-fix-20260923/0004-p66-descgfxlevel-fix.patch
git apply $D/quasar-device-name-20260923/0005-quasar-device-name.patch
git apply $D/p67-rasterizer-variability-20260923/0006-p67-binning-sync-diagnostics.patch
git apply $D/p69-cachepolicy-fix-20260924/0007-p69-cachepolicy-fix.patch
for p in 0008-p69c-cvc-init 0009-p69c-register-layout-knobs 0010-p69d-cvc-init-default-on \
         0011-p69e-preamble-pm4-overflow 0012-p69f-color-export-32abgr; do
  git apply $D/p69c-register-layout-20260927/$p.patch
done
git apply $D/p70-level1-20260927/0013-p70-level1-fixes.patch
git apply --recount $D/p71-level2-20260929/0014-p71-devicelocal-gtt-heap.patch
git apply $D/p71-level2-20260929/0015-p71b-honest-bc-feature.patch
git apply $D/rmilayout-default-20261001/0016-rmilayout-default-on.patch
git apply $D/p71f-memory-policy-20261001/0017-p71f-foreign-dmabuf-policy.patch
git apply $D/gta-import-va32-20261001/0018-import-va32.patch
git apply $D/descriptor-pool-exhaustion-20261001/0019-descriptor-pool-exhaustion.patch
git apply $D/vopd-capability-20261002/0020-honor-vopd-capability.patch
git apply $D/delay-capability-20261002/0021-honor-delay-alu-capability.patch
git apply $D/vertex-prolog-desc-20261002/0022-vertex-prolog-descriptor-formats.patch
```

Build options: those of `../../scripts/build-jim-radv-reference.ps1`, plus
`libdrm/expat/zlib:default_library=static` and `b_ndebug=true` (see
[`quasar/BUILDING.md`](../../BUILDING.md)).

## Verificação e limites

Geom8: `verify-mesa-series.py <source> <manifest> --through 31` aplica
0001–0031 e confere **109 arquivos**, incluindo os fixes 0026–0029 e
[0030/0031 BCn](bcn-decode-20261005/README.md). O default continua sendo a
série consolidada22; propostas exigem seleção explícita.
O addon `bcn-decode-20261005/perf1-default-mode2.patch` é **experimental**,
fora da lista de produção, e muda somente o default do modo de espera.

`../../scripts/verify-mesa-series.py` verifica produção22. O replay do
`visual1` adiciona quatro deltas diagnósticos e compara114 caminhos com a
árvore externa, sem compilar/executar GPU. Não omitir patches apenas porque
um pacote anterior funcionou em outro aparelho.

O replay estendido de geom2 (`--through 25`) acrescenta 0023, 0024 e 0025, nessa ordem:
**25 patches/109 arquivos PASS**, comparado com `mesa263-visual5-src`.
[Manifest](../../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/replay-geom2.json).
Propostas não são acrescentadas automaticamente à lista padrão ao fazer commit.

[0022 e controles](../../../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md),
[diag6](../../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md),
[0023 recebido](../../../data/devices/SM-S721B/2026-10-03-gtasa-hang/RESULTS.md).

- 0014 exige `git apply --recount` pelo cabeçalho de hunk histórico incorreto.
- 0007 tinha bit-position incorreto; 0016 estabelece o layout940 correto.
- `RADV_XCLIPSE_RSRC4GS=11` continua controle opcional, não fix demostrado.
- Não inferir estado atual de source/build externo de um relatório antigo:
  `mesa263-visual5-src` contém geom2 na conferência de 2026-10-04;
  `mesa263-p71b-src` ainda contém diagnósticos, não produção22/geom2 puros.
- 220/220 é comparação Quasar; 210/220 é contra stock.
- Estabilidade/CTS/compatibilidade geral continuam abertas.

Lineage e registros de builds antigos ficam no snapshot, sem eliminar hashes
ou evidência. O patch0001 combinado preserva a base reproduzível do port;
não é uma promessa de replay da história completa de outros forks.
