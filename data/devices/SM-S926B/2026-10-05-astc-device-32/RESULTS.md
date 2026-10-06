# ASTC astc1 no SM-S926B — controle nativo e transcode BCn→ASTC, 2026-10-05

Execução dos passos 1 e 2 da [continuidade do port](../2026-10-05-astc-port-31/RESULTS.md), com ADB,
jogo fechado, direto no ICD (sem Wrapper do launcher nem camada BCn). ICD:
`AMD_RADV_Quasar_v0.2.5_astc1.zip` → `vulkan.quasar.so`, sha256 `92284268…56984b` (igual no PC e no aparelho).
Pasta de trabalho no aparelho: `/data/local/tmp/quasar-astc-20261005-01/`. Logs: [raw/](raw/).
Nada foi instalado no launcher, nenhuma propriedade do sistema alterada.
**Contadores SGPU antes e depois de cada processo: iguais; ao final todos os seis em 0.**

## 1. Sampling ASTC nativo (`RADV_XCLIPSE_NATIVE_ASTC=1`, transcode desligado)

`run-astc-device.sh`: 4 casos, um processo por vez, 512 blocos / 8.192 texels cada, comparados com o
decodificador independente Arm (astcenc 5.7.0).

| Caso | wrong | max_error | guards | Contadores |
| --- | --- | --- | --- | --- |
| rgb | 0 | 1 | 0 | iguais |
| rgba | 0 | 1 | 0 | iguais |
| bc4 | 0 | 1 | 0 | iguais |
| bc5 | 0 | 1 | 0 | iguais |

**PASS 4/4 (`astc_native_matrix=PASS cases=4`).** A hipótese T# ASTC 4×4 UNORM = 133 vinda do 920 **funciona
no 940** para este caso (upload `CopyBufferToImage` + sampling 2D UNORM, 64×128). Não cobre sRGB,
mips, arrays, cubo, swizzles, cópias imagem→imagem nem estado compute pós-meta.

## 2. Transcode BCn→ASTC (`RADV_XCLIPSE_BC_TRANSCODE_ASTC=1` + nativo), `vk-bcn-pattern-probe`, `tight`, 128×128, API core

| Formato | Transcode desligado (geom8) | Transcode ligado | Observação |
| --- | --- | --- | --- |
| BC4 | PASS, wrong=0, max_delta 1 | sem hang/fault; **max_delta 9**, wrong 10.128/16.384 (>tolerância 1) | Previsão host: 10 |
| BC5 | PASS, wrong=0, max_delta 1 | sem hang/fault; **max_delta 34** | Previsão host: 37 |
| BC7 | PASS, wrong=0, max_delta 0 | sem hang/fault; **max_delta 161** | Previsão host: 161 |

**PROVEN:** o caminho executa na GPU do 940 sem erro, com os mesmos deltas do encoder host (o ICD realmente
usou o carrier ASTC). O "FAIL" do probe é a comparação **exata** (tolerância 1) contra o oracle BC: é a perda
do ASTC, já documentada, não uma falha de execução. **Qualidade continua NÃO aprovada** (BC7: erro de até
161/255 no padrão adversarial; não são texturas do RDR2). Com o transcode desligado o default continua
idêntico ao geom8 (3/3 PASS, como antes).

## 3. Custo do upload (`bench`, 512×512, 64 uploads, 3 pares alternados, mesma sessão)

`gpu_ms_per_operation` (ms por upload, GPU, frequência/DVFS não fixados):

| Formato | geom8 (decode exato) | ASTC (decode + encode) | Leitura |
| --- | --- | --- | --- |
| BC4 | 0,128 / 0,066 / 0,066 | 0,148 / 0,150 / 0,145 | ASTC **~2× mais lento** que o decode (1ª medida do exato foi ruído de clock) |
| BC5 | 0,262 / 0,248 / 0,256 | 0,234 / 0,247 / 0,252 | Sem diferença |
| BC7 | 1,091 / 1,271 / 1,133 | 1,102 / 1,047 / 0,948 | ~0–20% menor, dentro da variação |

**Conclusão de custo:** o transcode **não acelera** o upload. O ganho possível é de **memória** (BC5 3→2 B/texel,
BC7 5→2 B/texel, teórico) e de largura de banda de amostragem, não medidos aqui.

## 4. Relação com o FPS do RDR2

O FPS é igual e baixo em todas as versões e a GPU aparece subutilizada
([análise](../2026-10-05-rdr2-benchmark-geom8-perf1-30/RESULTS.md)). Como o ASTC não reduz tempo de GPU do
upload e o gargalo não está na GPU, **não há base nos logs para esperar ganho de FPS do ASTC**. O possível benefício
é reduzir pressão de memória, e isso só se confirma medindo `VmSwap`/`MemAvailable` no jogo.

## 5. Estado e próximos controles

- **PROVEN:** ASTC nativo 4×4 UNORM 2D (4 casos); transcode BC4/BC5/BC7 executa e produz o erro previsto, sem
  alterar contadores.
- **NOT TESTED:** sRGB, mips/arrays/cubo/swizzles, cópias, estado compute após o meta, BC6H/SNORM sob a flag,
  qualidade em texturas reais, memória do processo, jogo/FPS, regressão 220.
- Próximo passo seguro: matriz BC4/5/7 UNORM+sRGB com todas as variantes (`run-bcn-emulated-device.sh` com as
  duas flags, só observando parada/contadores), depois comparação visual com textura real. O qualificador de
  qualidade (busca de endpoints/partições BC7) vem antes de qualquer teste no RDR2.
- Não executados: grow-test, jogo, mudança de modo de espera. perf1 permanece FAIL no relato.
