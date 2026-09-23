# P6.2 — captura stock, PM4, shaders e estado do primeiro triângulo

Data: 2026-09-22  
Alvo: SM-S926B, Exynos 2400 / Xclipse 940, Android 16, sem root  
Mesa base: `26.3.0-devel`, commit
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`

## Resultado executivo

O primeiro triângulo pelo Quasar/RADV **ainda não é PASS**. O controle Samsung
stock, executando exatamente o mesmo SPIR-V, vertex buffer, render pass,
queries e readback, é PASS no mesmo aparelho:

```text
pipeline_stats ia_vertices=3 vs_invocations=3 clip_invocations=1 clip_primitives=1 fs_invocations=1152
framebuffer_readback red_pixels=1152 black_pixels=2944 wrong_pixels=0 guard_violations=0
first_triangle=PASS wrong_pixels=0 guard_violations=0 gpu_completed=1
```

O Quasar chega repetidamente até uma primitiva de clipping, mas não produz
fragmentos nem pixels:

```text
pipeline_stats ia_vertices=3 vs_invocations=3 clip_invocations=1 clip_primitives=1 fs_invocations=0
framebuffer_readback red_pixels=0 black_pixels=0 wrong_pixels=4096 guard_violations=0
first_triangle=FAIL
```

Foram seis repetições consecutivas desse resultado com `RADV_DEBUG=nocache`.
Houve uma execução isolada, logo após habilitar `RADV_DEBUG=shaders,nocache`,
com `fs_invocations=312`; ela ainda produziu zero pixels e não se repetiu nas
seis execuções seguintes. Portanto é registrada como **observação
intermitente, NOT PROVEN**, e não como avanço funcional.

## O que foi acrescentado ao repositório

- `quasar/tools/vk-triangle-offscreen.c` agora aceita `system` para testar o
  loader/ICD Samsung com o mesmo harness usado pelo ICD em desenvolvimento.
- O harness pode pedir um dump BPMD por `QUASAR_BPMD_PATH`. No kernel deste
  aparelho o caminho público não produziu um dump utilizável; o teste falha
  fechado e informa o estágio.
- `quasar/tools/android-amdgpu-ib-capture.c` é um interposer Android por
  `LD_PRELOAD`. Ele observa somente a UAPI DRM, relaciona GEM handle, mmap e
  VA, captura IBs antes do submit e, opcionalmente, BOs mapeados antes de
  `munmap`. Não altera argumentos nem o command stream.
- `quasar/scripts/decode-pm4.py` decodifica pacotes e estado acumulado de
  registradores usando os headers gerados pelo próprio Mesa, sem manter uma
  segunda base de registradores no Quasar.

Exemplo de captura stock:

```sh
QUASAR_IB_CAPTURE_BOS=1 \
QUASAR_IB_CAPTURE_PREFIX=/data/local/tmp/quasar-p6/stock \
LD_PRELOAD=/data/local/tmp/quasar-p6/libquasar_ib_capture.so \
./vktri system triangle.vert.spv triangle.frag.spv
```

## Identidade dos binários

Driver Samsung stock extraído de `Xclipse940.zip`:

- `vulkan.samsung.so` SHA-256:
  `34F419064DBBB635FB67F8926A8A3360CA96EB7BC38F862AE5CE832986F0089B`
- GNU build ID: `7b6134ba45f561f28b006e07ef075b4d4c429bcd`

Build Mesa experimental usado na comparação final:

- `libvulkan_radeon.so` SHA-256:
  `AA03CDBF0E12C94AC0BE9C03F975FC8BC831FD265F726BA2F1DC168472A81036`
- GNU build ID: `6cfb6b253ffedf6dc61005cc08ab3e4d0a7d535b`
- esse binário inclui experimentos locais descritos abaixo e **não foi
  promovido** ao patch RADV versionado, pois não há correção causal provada.

## Captura PM4 stock

O hook capturou cinco IBs resolvidos do caminho Samsung. SHA-256:

| IB | SHA-256 |
| --- | --- |
| `stockib-0000.txt` | `1B582AA846E47F7569CA6092D16A956E59DC40C83C7AABE40B26C01B56D97660` |
| `stockib-0001.txt` | `49A701856468632DC7590DB7785B06D8A2D5DB305ADE90F4EF3B2F4300362355` |
| `stockib-0002.txt` | `B40792F8B6E404BBA1BE36C69E266C38B67A9554F7E91EB1A0225B5950EACF5F` |
| `stockib-0003.txt` | `6EF7D58E492D9BD949A535B11471B06DBAB1C6EC9E2057DF0435BEF198AC4109` |
| `stockib-0004.txt` | `EE51C4905AEC6BB46BA6193468AE39FAF3979EE05F4D8DE90D32FC6C567D2BC5` |

O draw está no último IB. A comparação precisa aplicar o remap MGFX/Titan;
nomes impressos diretamente a partir de endereços lógicos podem ser
enganosos. Depois da conversão para o endereço físico efetivamente recebido,
quatro palavras importantes do build experimental ficaram iguais ao stock:

| Estado físico | Stock | Quasar experimental |
| --- | ---: | ---: |
| `VGT_SHADER_STAGES_EN` | `0x06412010` | `0x06412010` |
| `VGT_GS_ONCHIP_CNTL` | `0x10020040` | `0x10020040` |
| `VGT_GS_INSTANCE_CNT` | `0x00000000` | `0x00000000` |
| `CB_COLOR0_ATTRIB3`/swizzle | `0x0105c000` | `0x0105c000` |

Isso não produziu pixels. Logo, igualdade nesses registradores é necessária
para a comparação, mas não suficiente para declarar a configuração correta.

## Superfície de cor

O valor antigo do RADV para o atributo físico de cor era `0x05a58000`: modo
`D_X22`, FMASK não nulo e CMASK alinhado. O stock usa `0x0105c000`: modo 23,
`ADDR_SW_4KB_R_X`, sem FMASK e sem CMASK alinhado.

Um experimento local adicionou `ADDR_SW_4KB_R_X` ao conjunto 4 KiB/render do
addrlib, escolheu o conjunto `R` para cor no Xclipse 940 e zerou FMASK/CMASK no
descritor. A imagem passou a ter `size=16384`, `alignment=4096` e a palavra
física ficou byte a byte igual à stock. Mesmo assim, o triângulo continuou
falhando. O delta não foi promovido isoladamente porque ainda não há prova de
que ele seja correto para os demais usos de imagem.

## Captura de shader stock e Quasar

O modo opcional de BO do hook capturou quatro snapshots do BO de shader stock
em `VA=0x100040000`, todos com 65536 bytes:

| Snapshot | SHA-256 |
| --- | --- |
| `0007` | `8A7826363B3863BD2433FD3A900F5947F35F75EF3985400CDFB6090FD52735EF` |
| `0008` | `5055F4F43563760CAC942AEEB3ED156B6128AEBF3B0F5F8891FF693894E485C4` |
| `0009` | `BA928988618373AF69E2EAE11D037B73027C7CB8CC20C0FD452C17B49AF0E900` |
| `0010` | `1A506863E269BBDB561A9C468C72A6741B714812D5602BA0A5A8CA5A4218E9AF` |

O último snapshot contém os dois shaders: VS/NGG no offset `0x000` e PS no
offset `0x200`. O PS stock mínimo começa por:

```text
b080200a bf840003 7e000280 f8b2180f 00000000 bfb00000
```

O BO de código Quasar capturado tem SHA-256
`110E796E6C031A560DE45843B11D3FE4EFBBAA92EFD44A34F0FA22FB8AE2AF48`.
Seu PS no offset `0x200` começa por:

```text
7e0002ff 00003c00 7e0202ff 3c000000 f800080f 80800100 bfb00000
```

A diferença estrutural mais útil está no pre-raster:

- stock usa um shader de primitive export direto, sem LDS, com
  `SPI_SHADER_PGM_RSRC2_GS=0x16` e 11 user SGPRs;
- ACO/Quasar usa o lowering NGG genérico, inclui LDS e expõe uma ABI de user
  SGPR diferente (`RSRC2` observado `0x00400010` no estado comparado).

Essa é a próxima fronteira técnica real. Copiar só os dwords do shader stock
não é seguro: o shader stock consome uma ABI de user data e descritores
diferente da do RADV.

## Diagnósticos de memória e color write

Todos os casos abaixo completaram a fila e mantiveram as guardas intactas:

| Caso | Resultado |
| --- | --- |
| stock, draw normal | 1152 vermelhos, 2944 pretos, `wrong=0` |
| Quasar, draw normal | 0 vermelhos, 0 pretos, `wrong=4096` |
| clear de imagem optimal | readback todo zero |
| fill GPU da alocação + leitura por imagem | readback todo zero |
| imagem linear sem seed | memória direta e readback zerados |
| imagem linear com seed CPU + alias buffer | 4096 pretos preservados |
| fill por buffer antes do draw + alias readback | padrão preto preservado; draw não o substituiu |

O `command_status_word=0x12345678` volta correto em todos esses caminhos. Isso
separa falha de acesso/estado da imagem de uma fila que não executou.

## Experimentos Mesa não promovidos

O build experimental também testou, em conjunto, estes deltas 940-específicos:

- bypass do primitive-rate combiner;
- palavras de binner, VRS, AA, NGG mode e scissor aproximadas/igualadas ao
  stock;
- `GS_W32_EN`, workgroup 64, WGP mode e NGG culling desligado;
- `VGT_GS_INSTANCE_CNT=0`, `VGT_GS_ONCHIP_CNTL` igual ao stock;
- `PGM_RSRC3_PS=0` e variações de `SPI_PS_INPUT_ADDR/ENA`;
- eventos explícitos de flush do color buffer;
- superfície 4 KiB `R_X` e metadata de cor desativada.

Nenhum conjunto produziu o readback correto. Uma tentativa wave32 fez a query
travar e foi removida; `RADV_DEBUG=nongg` também já havia travado. Esses
experimentos permanecem fora do patch reproduzível: registrar tentativa não é
o mesmo que promover código sem evidência.

## Referências externas revisitadas

- `JimVulkan/radv-xclipse`, HEAD observado em 2026-09-22:
  `5e7f0c29bb9a5416471ba995dab9a21537823fc1`. Continua sendo a melhor fonte
  externa para o caminho Xclipse/RADV, mas não contém um backend pronto para
  o 940.
- `mxxme-dev/radv-xclipse-patches`, HEAD observado em 2026-09-22:
  `d1b295e8c61c013c454e8015983a1d6b6df82bf2`. Útil para histórico de bring-up
  e WSI; não resolve a ABI gráfica 940.
- `vulkan.gpuinfo.org` report 51865 identifica vendor/device/família, mas é um
  wrapper AMD/Windows. O relatório Xclipse 960/GFX1201 também não autoriza
  importar registradores ou ISA para o Xclipse 940.

Nenhum encoding, registrador ou capability foi promovido por analogia com
Xclipse 920/960 ou AMD discreta.

## Classificação ao encerrar P6.2

| Item | Estado |
| --- | --- |
| controle Samsung, triângulo + pixels | **PROVEN** |
| captura PM4 stock sem root | **PROVEN** |
| captura dos shaders stock | **PROVEN** |
| VS/NGG Quasar chega ao clipper | **PROVEN** |
| primitive export/raster Quasar | **IMPLEMENTED / NOT PROVEN** |
| fragment shader Quasar | **IMPLEMENTED / NOT PROVEN** |
| color write/readback Quasar | **IMPLEMENTED / NOT PROVEN** |
| primeiro triângulo Quasar | **FAIL**, não fechado |
| compute P5.2 | permanece **PROVEN**; não foi alterado nesta etapa |

Ponto de retomada: comparar a ABI e o primitive export direto do shader stock
com o lowering NGG do ACO antes de qualquer nova alteração de registrador. O
controle stock elimina hardware, SPIR-V, harness e render target como causas
gerais; a falha restante está no caminho gráfico do port.
