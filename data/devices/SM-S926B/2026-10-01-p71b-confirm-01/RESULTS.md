# P7.1b no SM-S926B: série 0001–0015 reproduzida do repositório e patch 0016 (2026-10-01)

**Classificação: PROVEN no SM-S926B.** O ICD compilado só a partir do Mesa
oficial e dos patches versionados (sem nenhum binário do aparelho de build do
colaborador) reproduz no S926B tudo o que P6.9c–P7.1b mediram no SM-S721B:
triângulo determinístico, Nível 1 com 210/220 resultados idênticos ao stock (as
mesmas 10 diferenças) e matrizes compute iguais ao P5.2. O patch **0016** liga
por padrão o layout MGFX2 de `CB_RMI_GL2_CACHE_CONTROL` e desfaz a regressão do
0007: o registro enviado ao hardware passa a ser `0x00800040`, igual ao stock.

## Identidade

- SM-S926B (Galaxy S24 Ultra), `ro.hardware=s5e9945`, serial `RQCWC05E23D`,
  build `samsung/e2sxxx/e2s:16/BP4A.251205.006/S926BXXSHDZH3:user/release-keys`.
- Testes como `uid=2000(shell)`, SELinux Enforcing, `/dev/dri/renderD128`
  `crw-rw-rw- root graphics`. O aparelho tem root (KernelSU) nesta data, mas nenhum
  teste o usou: o método é o mesmo do S721B.
- O aparelho reiniciou uma vez durante a preparação, antes de qualquer teste de GPU
  (`sys.boot.reason=reboot`, reinício pedido, não panic nem watchdog).

## Build a partir do repositório

Mesa `e1f3f372` limpo (fetch raso do repositório oficial) + série na ordem do
[índice](../../../../quasar/radv-integration/mesa-26.3-devel/README.md) (0014 com
`--recount`), NDK r29, meson do runtime Python, glslang 16.6.0; subprojetos
baixados pelo meson. **832/832 ações, 0 warnings.** Comando exato e hashes em
[`raw/build-info/build-manifest.txt`](raw/build-info/build-manifest.txt).

| Artefato | SHA-256 |
| --- | --- |
| `icd_p71b.so` (0001–0015) | `ff1379b0…7d05f157` |
| `icd_p71b_0016.so` (0001–0016) | `aa5c4c96…6abbe16a` |
| `gfx/vktri` | `4bdf4ec1…c7cf4d8` (o mesmo de P6.8 e do P6.9c no S721B) |
| `l1/vkscenes` | `610191c3…5eadb2a` |
| `libquasar_ib_capture.so` | `1a674c9e…f344c37` (o mesmo binário do interposer do P6.8) |

O preâmbulo gráfico usa `1201/2408` dwords de PM4, o mesmo valor medido no S721B.

## 1. Triângulo: o CVC é a causa também no S926B

`seq-p69c.sh`, pares alternados `stock → X`, processo novo por execução, cache de
shader desligado, blocos `stock off stock nocvc stock off stock rmi` ×10.
Critério pela imagem (pequeno 1152 vermelhos/2944 pretos; grande 4096 vermelhos).

| Configuração | Pequeno | Grande | `fs_invocations` |
| --- | --- | --- | --- |
| stock | 40/40 | 40/40 | 1152 / 4096 |
| `off` (padrão do ICD, CVC ligado) | **20/20** | **20/20** | 312 / 1024 |
| `rmi` (`RADV_XCLIPSE_RMILAYOUT=10`) | 10/10 | 10/10 | 312 / 1024 |
| `nocvc` (`RADV_XCLIPSE_CVCINIT=0`) | **2/10** | **0/10** | ver abaixo |

As falhas sem CVC são **as assinaturas de P6.7–P6.9 neste mesmo aparelho**: no
pequeno `fs=206 red=752` (5×) e `fs=186 red=688` (3×); no grande `fs=704 red=2816`
(5×) e `fs=544 red=2176` (5×). Nenhum travamento nem zero nesta rodada. Com o CVC,
todas as execuções dão imagem completa. Brutos em [`raw/triangle/`](raw/triangle/).

## 2. Nível 1: 210/220, as mesmas 10 diferenças do S721B

`run-scenes.sh`, 57 cenas, uma por processo; 52 rodam e 5 são puladas por
capacidade ausente nos dois drivers (D24/X8D24, MSAA 8×).

| Comparação | Resultado |
| --- | --- |
| stock × stock (segunda passada) | 220/220 |
| **stock × `icd_p71b`** | **210/220** |
| `icd_p71b` × `icd_p71b` + `RMILAYOUT=10` | 220/220 |
| stock × `icd_p71b_0016` | 210/220 |
| `icd_p71b` × `icd_p71b_0016` | 220/220 |

As 10 diferenças são, cena por cena, as do relatório p71b do S721B (`blit` 3,
`clear_img`/`clear_rp` R8UI fora do intervalo, `msaa_rgbx_2x`/`4x` resolve R5G6B5,
`msaa_shading_4x` ±1, `tex_mip` aniso, `vtx_formats`), e a única diferença de
capacidade também (`vfmt=90`, R16G16B16_SFLOAT como vértice, que o stock não tem).
Relatórios e PNGs das diferenças em [`raw/level1/`](raw/level1/).

## 3. Compute

Scripts originais (`quasar/scripts/test-abi-device.sh`, `test-p6-device.sh`) com o
`vkl`/`vkm` e os SPIR-V do diretório de compute do P5.2:

| ICD | ABI | P6 |
| --- | --- | --- |
| `icd_p71b` | `pass=9 unsupported=3 fail=0` | `pass=35 unsupported=2 fail=0` |
| `icd_p71b_0016` | `pass=9 unsupported=3 fail=0` | `pass=35 unsupported=2 fail=0` |

Iguais ao P5.2 deste aparelho. Logs em [`raw/compute/`](raw/compute/).

## 4. Patch 0016: `CB_RMI_GL2_CACHE_CONTROL` no layout do 940

[`0016-rmilayout-default-on.patch`](../../../../quasar/radv-integration/mesa-26.3-devel/rmilayout-default-20261001/0016-rmilayout-default-on.patch):
o layout MGFX2 (posições GFX10.3, como no header do kernel do 940) passa a padrão;
`RADV_XCLIPSE_RMILAYOUT=11` volta ao ramo do 0007 para A/B.

Valor capturado no command stream do triângulo com o interposer
([`raw/capture/cb-rmi-gl2-cache-control.txt`](raw/capture/cb-rmi-gl2-cache-control.txt)):

| Driver | `0x028410` |
| --- | --- |
| stock | `0x00550055` → **`0x00800040`** |
| `icd_p71b_0016` (padrão) | `0x00550055` → **`0x00800040`** |
| `icd_p71b_0016` + `RMILAYOUT=11` (comportamento do 0007) | `0x00550055` → `0x00880004` |

O primeiro valor vem da tabela de ctx init, igual nos dois drivers. Regressão do
0016: triângulo 10/10 em cada geometria, Nível 1 220/220 contra `icd_p71b`, compute
`9/3/0` e `35/2/0`. O efeito visível no Nível 1 é nenhum: é correção de encoding.

## Limites

- Nível 2 (GameNative) não foi rodado neste aparelho.
- O binário do colaborador (`icd_p71b` do S721B) não tem hash registrado; a
  comparação é de resultados, não de bytes.
- `RADV_XCLIPSE_RSRC4GS` segue desligado e não foi medido aqui.

## Reproduzir

```sh
D=/data/local/tmp/quasar-p71b   # gfx/vktri + spv, l1/vkscenes + l1/spv, seq-p69c.sh, run-scenes.sh
cd $D && export HARNESS=./gfx/vktri ICD_REF=./icd_p71b.so ICD_NEW=./icd_p71b.so
sh seq-p69c.sh small stock off stock nocvc stock off stock rmi    # ×10 na rodada medida
sh run-scenes.sh stock system; sh run-scenes.sh p71b ./icd_p71b.so
# no PC
python quasar/scripts/compare-scenes.py <stock> <p71b> --md report.md
sh quasar/scripts/test-abi-device.sh $D/compute RQCWC05E23D <adb>
sh quasar/scripts/test-p6-device.sh  $D/compute RQCWC05E23D <adb>
```
