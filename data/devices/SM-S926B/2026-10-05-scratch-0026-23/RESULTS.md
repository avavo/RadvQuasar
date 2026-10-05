# 0026 — scratch do 940, SM-S926B, 2026-10-05

Continuação da investigação do RDR2 ([diag3](../2026-10-05-rdr2-diag3-capture-22/RESULTS.md)).
Patch: [0026](../../../../quasar/radv-integration/mesa-26.3-devel/scratch-base-20261005/README.md).
ICDs: geom2 (`bf7e115d4cf45884…`, produção anterior) e geom2 + 0026
(`584498364e9bd491…`, o mesmo do pacote geom4). Pacote
`AMD_RADV_Quasar_v0.2.5_geom4.zip` (só `meta.json` + `vulkan.quasar.so`) sha256
`9c9e502dd06335fd09dc23416e4dd49e0974fae37354f9079e78489c7572e905`,
enviado ao Download do aparelho e conferido por hash.

## Scratch antes e depois ([raw/ab-before-after](raw/ab-before-after), [raw/scratch-waves.txt](raw/scratch-waves.txt))

| Sonda | stock | geom2 | geom2 + 0026 |
| --- | --- | --- | --- |
| compute, 1 workgroup (`vk-scratch-probe ... scratch`) | PASS | 64/64 zero, GPF+1, GHG+1 | PASS |
| fragment (`fs_scratch`) | `30ec87ce` | nada desenhado, GPF+1, GHG+1 | `30ec87ce` |
| `scratch_waves`, 64 WG | PASS | 4096/4096 errado, GPF+1, GHG+1 | PASS |
| `scratch_waves`, 1.024 e 8.192 WG | PASS | não rodado | PASS (até 524.288 threads) |

O caso de 8.192 workgroups mostra que o stride de scratch por wave (`TMPRING_SIZE`
em unidades GFX10_3) não sobrepõe waves concorrentes.

## Regressões do caminho alterado

- `vk-geom-probe` 10/10 ([raw/geometry](raw/geometry)), contadores estáveis.
- P7.2 9/9 ([raw/p0026](raw/p0026)).
- Nível 1: 220/220 iguais à referência ([raw/regression-compare.txt](raw/regression-compare.txt)).

## Relação com o RDR2

Nas capturas do jogo houve timeouts repetidos (mediana ~6 s), page fault e 1–0 FPS.
Shaders com scratch no geom2 produzem exatamente page fault + hang, e jogos grandes
como o RDR2 têm shaders com spill. Era a explicação candidata. **Resultado no jogo:** com o geom4 o RDR2 trava no mesmo
ponto (GTO +1, sem page fault novo, DEVICE_LOST); o 0026 não é a causa desse hang.
Continuação em [0027](../2026-10-05-rdr2-pws-0027-24/RESULTS.md).
