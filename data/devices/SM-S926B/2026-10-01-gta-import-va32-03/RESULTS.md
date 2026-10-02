# 0018 — import FD na janela GPU de 32 bits; GTA SA continua OPEN

2026-10-01, SM-S926B / Xclipse 940, Android 16, ADB sem root.
Mesa `26.3.0-devel`, base obrigatória
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, série **0001–0018**.

**PROVEN:** o 0017 importava um descriptor heap OPAQUE_FD fora da janela
32-bit exigida pelo próprio RADV. O 0018 corrige esse caso, executado na GPU.
**GTA SA / 0018: TESTED / FAIL** tanto com descriptor buffers ativos quanto
efetivamente desligados. Não atribuir o hang do jogo ao bug nativo corrigido.
O A/B `auto` → `opaque` do jogo ainda não foi coletado nesta publicação.

**Nota posterior:** o controle opaque/off foi coletado e também FAIL.
O [relatório diag1](../2026-10-01-gta-diag1-04/RESULTS.md) registra esse
lançamento e um addon diagnóstico separado, não nova correção de gameplay.
Esta rodada 03 preserva os resultados do 0018 puro.

## Reprodutor nativo e correção

`vk-descriptor-buffer-probe.c` usa Vulkan nativo, ACO e BDA. Cria heap
coerente de 4 MiB, escreve descriptors com `vkGetDescriptorEXT`, exporta
OPAQUE_FD, importa com o mesmo tipo válido e usa o heap importado em compute.
Não envolve Wrapper, Wine, FEX ou WSI; não é um teste x86.

| Etapa no SM-S926B | 0017 | 0018 |
| --- | --- | --- |
| Requisitos do heap / tipo escolhido | mask `0x4`, tipo 2 | iguais |
| VA original | `0xffff800000200000` | igual |
| VA importada | `0xffff800100200000` | `0xffff800000600000` |
| High32 na janela exigida | FAIL, `ffff8001` em vez de `ffff8000` | PASS |
| Dispatch com heap importado | **não submetido**, gate fail-closed | PASS em três offsets |

Baseline: `opaque_descriptor_address=FAIL high32_changed=1 submit_attempted=0`.
Não submetemos deliberadamente o endereço incorreto para provocar um hang.
0018: offsets **0, 4096 e 4194272**, 64 resultados por dispatch,
`wrong=0 guard_violations=0 gpu_tested=1`. Guards são dos buffers de
entrada/saída; não cobrem todos os bytes do descriptor heap.

No código, allocations normais respeitavam `RADEON_FLAG_32BIT`, mas
`buffer_from_fd` não recebia esse flag e alocava só com `AMDGPU_VA_RANGE_HIGH`.
O patch passa **somente o bit 32BIT do memoryType selecionado, somente no
Xclipse 940**, até o winsys de import FD. A VA usa também
`AMDGPU_VA_RANGE_32_BIT`; high32 incorreto retorna
`VK_ERROR_INVALID_EXTERNAL_HANDLE` com cleanup, antes do mapeamento/submissão.
AHB usa flags=0, como antes. Outros modelos não ganham esta política.

São seis arquivos Mesa: `radv_buffer.{c,h}`, `radv_radeon_winsys.h`,
`radv_device_memory.c`, `radv_android.c`, `winsys/amdgpu/radv_amdgpu_bo.c`.
Sem mudar PTE/cache policy, PM4, shaders, anúncio de features ou wave size.
0016/RMILAYOUT=1 e política foreign-DMA/AHB do 0017 preservados.
Não importamos encodings de outra Xclipse/AMD.

## Matriz e regressão coletadas antes de abrir o GTA

| Caso | Resultado real |
| --- | --- |
| Descriptor sets × descriptor buffers; SSBO64, storage image R32_UINT local1/local64 | 12 PASS: seis Quasar, seis Samsung |
| Descriptor buffer OPAQUE_FD importado | Quasar PASS; Samsung SKIP neste harness |
| Total da matriz descriptor | **13 PASS / 1 SKIP**, nenhum FAIL |
| Política FD/AHB old × new | oito linhas POLICY idênticas |
| OPAQUE/placed mapping CPU↔GPU; DMA_BUF nativo | PASS no 0017 e 0018, wrong=0/guards=0 |
| AHB T1–T4, 64×64, três frames | 14/14 no 0017, 0018 e pacote 0018 via HAL |
| Triângulo | 10/10 por driver: 0017, 0018, Samsung; wrong_pixels=0/guards=0 |
| 57 cenas por driver | 52 DONE / 5 SKIP; 220 readbacks por driver |
| 0017 × 0018 | **220/220** iguais, D24 com top byte indefinido mascarado |
| Samsung × 0018 | **210/220**, mesmas dez diferenças conhecidas |
| Compute ABI / P6 | **9 PASS / 3 UNSUPPORTED / 0 FAIL**; **35 / 2 / 0** |
| P7.2 padrão / wave64 exigida | Quasar 3/9 e 7/9; Samsung 9/9 nos dois |
| Série sobre base pristine | **18 patches / 100 arquivos / PASS** |

O SKIP Samsung tem mask `0x6a00`, sem tipo HOST_VISIBLE|HOST_COHERENT
para este heap externo. Não é FAIL de GPU nem ausência geral de descriptor
buffers: os casos Samsung não externos passaram usando a extensão.
P7.2 mantém TF/resume FAIL e os quatro robust/null image/texel FAIL no
padrão, PASS com wave64. O teste válido de leitura R32_UINT local1/local64
passa sem isso; não concluir que toda operação wave32 é quebrada.

Os probes não provam samplers, graphics com descriptor buffers, todos os
formatos, robust/null images, mapeamento FEX abaixo de 4 GiB ou gameplay.
Os novos shaders usam ACO, não expandem o encoder Quasar.

Verificador fail-closed: [`verify-0018-regression.py`](../../../../quasar/scripts/verify-0018-regression.py).
Confere todos os nomes/exits/veredictos, cardinalidades, VAs, comparação dos
readbacks e perfis P7.2, não apenas exit=0 do runner.
[`native-verification.json`](native-verification.json) registra hashes dos
logs e dos 660 readbacks; bins permanecem nos outputs locais ignorados.
Comparações: [0017 × 0018](scenes-old-new.md), [stock × 0018](scenes-stock-new.md).
[`series-replay.json`](series-replay.json), [`probe-build-manifest.json`](probe-build-manifest.json),
logs nativos em [`raw/`](raw/), [ABI](compute-abi.log), [P6](compute-p6.log).

## GTA SA: dois lançamentos do novo pacote, nenhum fix de gameplay

Mesmo runtime anterior: GameNative 1.2.1/Bionic, Proton 10 ARM64EC-2,
FEX 2605 EXTREME, DXVK `v2.7.1-1-gplasync`, auto, BCn GPU ligado.
O usuário confirmou usar o ZIP novo; log de adrenotools identifica
`Quasar-v0.1.8-0018` e carrega seu `vulkan.quasar.so`. Isso verifica ID/path,
não o hash do SO dentro do sandbox privado, que continua inacessível.

| Lançamento local | Configuração efetiva | Reset D3D9 → loss |
| --- | --- | --- |
| 20:04:30, ID 0018 | `DXVK_CONFIG` vazio; `descriptorBuffer : 1`; heaps 32 KiB/4 MiB criados | 20:05:24.802 → **20:05:35.653**, 10,851 s |
| 20:09:15, ID 0018 | DXVK registra `dxvk.enableDescriptorBuffer = False`; `descriptorBuffer : 0` | 20:10:03.028 → **20:10:14.435**, 11,407 s |

Primeira tentativa: a opção foi cadastrada como uma variável independente
`dxvk.enableDescriptorBuffer=False`, que o DXVK não leu. Corrigido o campo
para **nome `DXVK_CONFIG` / valor `dxvk.enableDescriptorBuffer = False`**,
o segundo lançamento realmente desligou a feature e também falhou.
Logo **descriptor buffers off sozinho não resolve este cenário**. Isso
não demonstra que o bug de import nunca afetava outros caminhos, nem exclui
problemas de descriptors tradicionais, memória, shaders ou WSI.

O usuário relatou que a imagem voltou por cerca de um segundo ao tirar
um print e morreu de novo. Os logs disponíveis continuam mostrando
device loss e counters posteriores zero; não demonstram recuperação do mesmo
`VkDevice` nem atribuição do evento ao screenshot. Nenhum screenshot pessoal
foi coletado/publicado. O controle Samsung da rodada anterior continua válido
somente na janela já documentada no [relatório A/B](../2026-10-01-gta-sa-dxvk-info-02/RESULTS.md).

Próximo fator isolado: **0018 + descriptorBuffer=0 + `auto` → `opaque`**,
sem mudar async/GPL, Proton, resolução ou jogo. Ainda NOT TESTED aqui.
Se não discriminar, restaurar o baseline e separar BCn CPU/GPU, shaders e
apresentação; não declarar um novo contorno ou force-wave64 global sem prova.
Não executamos probes GPU concorrentes ao GTA e não encerramos o jogo.

Logs privados integrais mantidos só em outputs ignorados, não em Git:

| Arquivo local em `quasar/` | Bytes | SHA-256 |
| --- | --- | --- |
| `build-gta-sa-db-off-20261001-2006/gamenative.log` | 728056 | `1e1a21f79c4180aea758bc948c9bb44597bd9b454f24b30be367bd948ed00c24` |
| `build-gta-sa-db-off-20261001-2014/gamenative.log` | 1724641 | `2139e66dc46028f54789c61cb4ab2ea3add3d6e147fda708652e8d89256e9b12` |

Segunda captura sobrepõe a primeira; não somar snapshots como quatro testes.
O sufixo `2014` é label do output; relógio do telefone nessa captura: 20:11.
Também coletado read-only o `wine_debug.log` público de GameNative em
`quasar/build-gta-sa-followup-20261001-2023/` (245208 bytes, SHA
`d4953b4c6bbb02669958d0e4d646c519d81e739f955d033ce2fc4481da3472c8`).
Confirma o lançamento off e o mesmo device loss, sem erro de CS/errno
amdgpu que atribua a causa. Não é um terceiro lançamento nem substitui
fault kernel. Logs disponíveis em `/sdcard/wrapper/logs` eram de Sunset
em setembro, não GTA; não foram tratados como evidência deste jogo.

## Referências locais fornecidas: `Documents/xclipse`

Inspecionado read-only, sem alterar esse repositório. O pacote Samsung
`kernels/2400 kernel/SM-S926B_16_Opensource.zip` tem SHA-256
`aa9350a14e7a7fa2f66d7385daeac10b5436a8b7524b30fc1bf12177e0e79f7a`.
Extraído apenas o SGPU do `Kernel.tar.gz` para um scratch em Temp.
Na função `amdgpu_device_get_job_timeout_settings` de `amdgpu_device.c`,
as atribuições executáveis são **gfx=5000 ms, compute=20000 ms** fora de
SR-IOV; o comentário diz 10000/sem timeout e está stale. Não usar esse
comentário para chamar os 10–11 s do jogo de timeout SGPU confirmado.

O ZIP delta DZF2/DZF3/DZG1 contém só três fontes DPU e README, não SGPU novo.
A fonte disponibilizada não foi identificada como a compilação exata do
firmware instalado `S926BXXSHDZH3`; device loss continua sem fault kernel
atribuído. Sem root, sem flash/kernel patches, sem ajuste de watchdog.
`drivers/Xclipse940.zip` foi inventariado (SHA
`afe19e6116b1458521b76c597d8ec91649487ecff0fd9ae0e7319ffa6e9b42e6`),
não usado como identidade binária do driver stock instalado. PDFs/920/950/960
não foram usados como prova de encoding do 940.

## Build e pacote

NDK r29 / API34, clang 21, glslang 16.6.0. Build incremental Mesa
**92/92**, sem warnings/errors. Replay 0017 baseline: 17/98 PASS; replay
final 0018: 18/100 PASS. Patch
[`0018-import-va32.patch`](../../../../quasar/radv-integration/mesa-26.3-devel/gta-import-va32-20261001/0018-import-va32.patch)
SHA `e7feb8ab690ade488ef7e810976e9a4156c3be8e1a7af8469a78bb6612d85cbb`.

| Artefato | Bytes / SHA-256 |
| --- | --- |
| ICD debug | `5425fcaad83f86368fd29e77de43f45ac2447de0bca0b54f6609829d263c8eb5` |
| SO stripped | 18261432 / `b2012f5c0050444aa79515bd15983af4420578c43644cc9022626a08a4450bec` |
| ZIP atual `AMD_RADV_Quasar_v0.1.8.zip` | 4387101 / `3543999c6ba8f521e4e41cdf4a1940380a966d4fd143161a692b4a2c5b2aa086` |

ZIP em Downloads, raiz exatamente `meta.json` + `vulkan.quasar.so`; stream
descompactado conferido contra o SO stripped. 0.1.7/r2 e seu backup não
foram substituídos. Importação/seleção no app foi feita pelo usuário.
Nome inicial `AMD_RADV_Quasar_v0.1.8-0018.zip`; encontrado depois renomeado
sem o sufixo, com o mesmo hash. Não recriamos/sobrescrevemos o arquivo.
Os metadados do ZIP diziam GTA pending quando gerados; esta sessão posterior
registra os testes FAIL, não promove o pacote a fix de GTA.

Outputs: `quasar/build-gta-0018-import-va32-20261001/`; device
`/data/local/tmp/quasar-gta-0018-20261001/`. Comandos reproduzíveis e escopo
em [README do patch](../../../../quasar/radv-integration/mesa-26.3-devel/gta-import-va32-20261001/README.md).
Tentativas iniciais descartadas: shader `.spv.spv` não abriu; image view
nula por erro do harness produziu zeros nos dois drivers. View explícita
foi adicionada antes da matriz válida. Stock sem tipo coerente foi classificado
como SKIP antes da matriz final. Um pull das três cenas falhou por faltar a
pasta host; pasta criada, outputs já concluídos coletados sem repetir GPU.
Esses erros de harness/coleta não são resultados de suporte do driver.
Verificador host: seis testes de parsing fail-closed PASS; shell syntax
dos dois runners PASS. Não rerodamos a suite histórica inteira de Python
que tinha falhas ambientais Windows/CRLF na rodada de setembro.
