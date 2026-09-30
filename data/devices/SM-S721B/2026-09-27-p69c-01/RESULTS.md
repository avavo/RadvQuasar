# P6.9c — bloco CVC não inicializado: causa da variabilidade do rasterizador (SM-S721B, 2026-09-27)

**Classificação: PROVEN no SM-S721B, com o fix por knob (`RADV_XCLIPSE_CVCINIT=1`).**
**Pendente: confirmação no SM-S926B** (onde P6.7–P6.9 foram medidos) e a
regressão compute P5.2, que não foi rodada nesta sessão.

Com o bloco Samsung `CVC_*` e `PA_SC_TILE_STEERING_OVERRIDE` zerados no ctx init,
o triângulo Quasar saiu correto em **143/143** execuções (as duas geometrias),
contra **50/67** sem o fix. Os modos de falha sem o fix são exatamente as
assinaturas de P6.7–P6.9 (`fs=206`/`red=752` no triângulo pequeno, `fs=704` no
grande), mais zero fragmentos e travamentos.

## Identidade

- SM-S721B (Galaxy S24 FE), `ro.hardware=s5e9945`, serial `RZCXC011D1J`,
  build `samsung/r12sxeea/r12s:16/BP4A.251205.006/S721BXXSDDZG1:user/release-keys`.
- ADB sem root: `uid=2000(shell)`, `context=u:r:shell:s0`, SELinux Enforcing.
  `/dev/dri/renderD128` `crw-rw-rw- root graphics`. Tela ligada (`mWakefulness=Awake`).

| Artefato | SHA-256 | Origem |
| --- | --- | --- |
| `icd_ref.so` | `b723a356…ba1187` | Mesa `e1f3f372` + 0001, p63/0002, 0003..0007, header P6.3 |
| `icd_p69c.so` | `eddb637e…1a5731` | o mesmo + header 0008 + 0009 (três knobs, todos off por padrão) |
| `gfx/vktri` | `4bdf4ec1…c7cf4d8` | `quasar/tools/vk-triangle-offscreen.c` atual, NDK r29 |
| `triangle.{vert,frag}.spv` | `85cd8f90…`, `7dcb0758…` | `2026-09-22-p62-graphics-capture-01/raw` |

Build: `quasar/radv-integration/mesa-26.3-devel/p69c-register-layout-20260927/`
(`build-p69c-windows.ps1`, `build-manifest-20260927-windows.json`). Cada arquivo
teve o SHA-256 conferido no aparelho depois do push.

## Método

`seq-p69c.sh` roda configurações **na ordem dada**, processo novo por execução,
cache de shader desligado. O ICD imprime em stderr os knobs que leu; toda linha
de resultado registra isso, e nenhuma execução teve knob diferente do pretendido.
Critério pela imagem, não pelo veredicto do harness (que só conhece o triângulo
pequeno):

- pequeno: `red_pixels=1152 black_pixels=2944 guard_violations=0`;
- grande (`QUASAR_BIG_TRIANGLE=1`): `red_pixels=4096 black_pixels=0 guard_violations=0`.

Desenho principal: pares alternados `stock → X`, porque os registros de contexto
**não são resetados entre processos** no MGFX (`CLEAR_STATE` é no-op) e cada
execução começa com o estado deixado pelo cliente anterior. `stock` é o driver
Samsung pelo `libvulkan.so` do sistema (controle positivo).

## Resultados (413 execuções de sequência + 4 do smoke test)

| Grupo | Pequeno | Grande |
| --- | --- | --- |
| stock | 123/123 (`fs=1152`) | 80/80 (`fs=4096`) |
| **com CVC** (`cvc`, `all`, `cvcrsrc4`, `cvcrmi`) | **83/83** (`fs=312`) | **60/60** (`fs=1024`) |
| sem CVC (`off`, `ref`, `rsrc4`, `rmi`) | 37/47 | 13/20 |

Falhas sem CVC: pequeno — 4× zero fragmentos (imagem inteira `00000000`, nem o
clear aparece), 4× parcial `fs=206 red=752 black=2160`, 2× travamento; grande —
5× zero, 1× parcial `fs=704 red=2816`, 1× travamento.

Por predecessor: **depois de `stock`, sem CVC 16/62 falharam; com CVC 0/141.**
Teste exato de Fisher unilateral ≈ 10⁻⁹. O smoke test acrescenta mais dois zeros
sem CVC depois de stock (pequeno e grande).

Travamentos: `rc=124` (timeout de 60 s), o processo para depois de
`vkQueueWaitIdle=VK_SUCCESS`, antes de ler os resultados. O aparelho se
recuperou sozinho; as execuções seguintes passaram.

Outros knobs, sempre sobre o CVC, 10/10 cada em cada geometria: `cvcrsrc4`
(`SPI_SHADER_PGM_RSRC4_GS` no layout MGFX2) e `cvcrmi` (`CB_RMI_GL2_CACHE_CONTROL`
nas posições GFX10). Sem regressão, mas também sem efeito mensurável neste teste:
são correções de encoding pelo header do kernel, não do sintoma.

Dados: `all-runs.tsv` (uma linha por execução, com o predecessor), `raw/`
(logs completos, `results.tsv` e `manifest.txt` de cada lote), `smoke-manifest.json`.

## Correção de leitura de P6.7–P6.9

`fs_invocations` **não** deve ser comparado com o stock. Com a imagem 100% correta,
o Quasar conta `fs=312` no triângulo pequeno e `fs=1024` no grande, contra
`1152`/`4096` no stock, ~1/4. P6.9 já tratava `1024` como correto no grande; no
pequeno, o valor equivalente é `312`, não `1152`. Portanto `312` era cobertura
**completa**, e só `186`/`206` (pequeno) e `704`/`544`/`128` (grande) eram
parciais. Os runs "312 sem pixels" de P6.2/P6.3 precedem a correção de
cor/cópia de P6.5/P6.6.

A razão ~1/4 sugere sombreamento em blocos 2×2 (os ajustes VRS do 940 no patch
p63 são candidatos) ou uma contagem diferente das estatísticas. **NÃO TESTADO**:
com um shader que varia por pixel, 2×2 apareceria como imagem pixelada. É o
próximo teste gráfico a fazer.

## Limites

- Um aparelho (S721B). No S926B, P6.9 mediu 0/20 com o ICD de referência, sem
  execução stock intercalada; o fix deve ser confirmado lá.
- Não isolado qual dos oito registros basta (`CVC_CNTL` com `ALLOW_SKIP_BIN` é o
  candidato óbvio). A semântica de `OP_MODE` não é conhecida.
- O stock ainda escreve `CVC_CNTL=0x81000000` por draw; replicar isso não foi
  necessário aqui.
- Regressão compute P5.2 não rodada.
- O knob continua desligado por padrão no `icd_p69c.so`. Promover a padrão é a
  próxima mudança, depois da confirmação no S926B.

## Reproduzir

```powershell
# no PC, pasta p69c-register-layout-20260927
./run-s721b.ps1 -SmokeOnly          # verifica o aparelho, faz push com hash
adb shell "cd /data/local/tmp/quasar-p69c && sh seq-p69c.sh small $(1..30 | % { 'stock off stock cvc' })"
adb shell "cd /data/local/tmp/quasar-p69c && sh seq-p69c.sh big   $(1..20 | % { 'stock off stock cvc' })"
```
