# ABI e `ac_shader_config` genéricos: Quasar deixa de depender do primeiro kernel

Data: 2026-09-20. Aparelho: SM-S926B, Android 16, firmware `S926BXXSHDZH3`,
SoC `s5e9945`, serial `RQCWC05E23D`. Execução sem root.

## Resultado

A instalação de 2026-09-19 provou que o RADV consegue executar código Quasar,
mas com três palavras fixas (`RSRC1=0x002c0000`, `RSRC2=0x00000006`,
`RSRC3=0x80000030`), um `exec_size` fixo, três user SGPRs exigidos por
comparação literal e um bloco local obrigatoriamente `64×1×1`.

Agora a configuração de lançamento é **derivada** do programa emitido, do
layout do pipeline e de constantes de perfil nomeadas. A prova de que a
derivação é real, e não uma reprodução das mesmas constantes, é que um shader
diferente produziu uma configuração diferente e executou corretamente:

| Bloco | `num_vgprs` | `exec_size` | `RSRC3` | Resultado |
| --- | ---: | ---: | --- | --- |
| `1×1×1` | 1 | 64 | `0x80000020` | 1/1 correto |
| `64×1×1` | 2 | 72 | `0x80000030` | 64/64 correto |

`RSRC3` mudou porque `INST_PREF_SIZE` é `DIV_ROUND_UP(align(exec_bytes + 3·64,
128), 128)`: 2 para 64 bytes, 3 para 72. `num_vgprs` mudou porque o programa
de bloco 1 não precisa do registrador de endereço `v1`. Nenhuma das duas
configurações está escrita no código.

## Matriz de workgroup × wave

Um único workgroup por dispatch, shader `B[id] = A[id] + 1`, dois SSBOs no
set 0. `required_subgroup` usa `VK_EXT_subgroup_size_control`.

| `local_size_x` | `required_subgroup` | wave escolhida | Resultado |
| ---: | ---: | ---: | --- |
| 1 | 64 | 64 | **PASS** 1/1, `rsrc3=0x80000020`, `vgprs=1` |
| 1 | — | 32 | fail-closed `program and pipeline wave size disagree` |
| 32 | — | 32 | fail-closed `program and pipeline wave size disagree` |
| 32 | 64 | 64 | **PASS** 32/32 |
| 64 | — | 64 | **PASS** 64/64 |
| 64 | 32 | 32 | fail-closed `program and pipeline wave size disagree` |
| 128 | — | 64 | **PASS** 128/128 |
| 256 | — | 64 | **PASS** 256/256 |
| 512 | — | 64 | **PASS** 512/512 |
| 1024 | — | 64 | **PASS** 1024/1024 |
| 8×8×1 | — | — | fail-closed `workgroup size uses Y or Z` |

Todas as execuções bem-sucedidas: `wrong=0 guard_violations=0`.

Duas conclusões separadas, que a matriz obriga a distinguir:

1. **Wave size e workgroup size não são a mesma coisa.** O bloco `32×1×1`
   falha fechado quando o RADV escolhe wave32 e passa quando wave64 é pedido;
   o bloco `64×1×1` falha fechado quando wave32 é pedido. O gate reage ao
   tamanho da wave, não ao tamanho do bloco.
2. **O bloco generalizou 16× acima do provado.** `1024×1×1` são 16 waves de 64
   lanes por workgroup e todas as 1024 lanes leem o valor certo, com o mesmo
   programa e a mesma configuração de `64×1×1`. Isso confirma que `v0` carrega
   o índice relativo ao workgroup em todas as waves, e não o índice dentro da
   wave — o que não estava provado antes.

Arquivo: [matrix-final.log](matrix-final.log).

## Cache

O caminho anterior desativava o cache inteiro em modo install. Agora a
identidade do backend (modo install, `SGPU_ABI_VERSION`,
`SGPU_CODEGEN_VERSION`, digest do perfil) entra no hash do pipeline, e o cache
fica ativo (`cached=1`).

A instrumentação nova imprime qual binário o cache devolveu; a primeira
palavra executável distingue os dois compiladores (`0xb080400a` = `s_version`
do Quasar, `0xb0038000` = ACO).

| Passo | Ambiente | Observado |
| --- | --- | --- |
| 1 | ACO, cache frio | compila |
| 2 | ACO | hit `compiler=aco exec_size=48 rsrc1=0x402c0001 rsrc3=0x00000000` |
| 3 | Quasar, com entrada ACO presente | **recompila** pelo Quasar, não usa a entrada ACO |
| 4 | Quasar | hit `compiler=quasar exec_size=72 rsrc3=0x80000030` |
| 5 | ACO, com ambas presentes | hit `compiler=aco`, não a entrada Quasar |

As duas direções da contaminação estão fechadas e medidas, não inferidas.
Arquivo: [cache.log](cache.log).

Shaders diferentes também não compartilham entrada: com `add1_64`, `add1_128`
e `add1_1` no mesmo diretório de cache, cada um compilou uma vez e depois
acertou a própria entrada, com o `exec_size`/`RSRC3` correspondente.
Arquivo: [cache2.log](cache2.log).

## Configuração do ACO, medida

O log de cache revelou, pela primeira vez, a configuração que o próprio RADV
produz para esta peça:

```
ACO:    rsrc1=0x402c0001  rsrc2=0x00000006  rsrc3=0x00000000  exec_size=48
Quasar: rsrc1=0x002c0000  rsrc2=0x00000006  rsrc3=0x80000030  exec_size=72
```

Isso confirma, com medição e não por leitura de código, que
`radv_postprocess_binary_config()` define `MEM_ORDERED=1` (bit 30) e deixa
`RSRC3=0` para esta peça, que o RADV classifica como GFX10_3. O Quasar lança
com `MEM_ORDERED=0` e o layout GFX11 de `RSRC3`.

**Consequência honesta:** as duas configurações executam o mesmo shader
corretamente. Portanto `MEM_ORDERED=0` e `IMAGE_OP=1` são o que o Quasar
lançou e continuam funcionando, mas **não está provado** que sejam
necessários. Estão registrados como constantes de perfil nomeadas, não como
requisitos.

## Verificação de ABI entre dois derivadores independentes

O RADV preenche `radv_shader_info.cs.uses_thread_id/uses_block_id/
uses_local_invocation_idx/uses_grid_size` a partir do NIR. O Quasar reporta
`sgpu_shader_usage.reads_*` a partir das instruções que emitiu. Os dois são
comparados com igualdade exata nas duas direções, porque:

- um valor lido mas não declarado não é pré-carregado pelo hardware;
- um valor declarado mas não lido significa que o lowering descartou parte do
  cálculo de endereço — a falha que produz resultado plausível e errado.

No aparelho, o log de rejeição imprime os dois lados
(`host_tid=... quasar_tid=...`), então uma divergência é visível e não apenas
um código de erro.

## Regressões

- ACO continua correto no mesmo ICD, inclusive para o shader `8×8×1` que o
  Quasar recusa: `vkCreateComputePipelines=VK_SUCCESS`, 64/64.
- Testes host: `xir_prog 26/16`, `isa 32/13`, `xirp_multi 24/55`, todos com
  `golden_equivalence=1`; `config 72/26` com `launched_config_reproduced=1`.
- Verificação de tipos do overlay sem build do Mesa:
  `radv_overlay_check=PASS extracted_lines=142`.
- Os cinco clientes SGPU no aparelho, recompilados com `sgpu_config.c` junto,
  mantiveram as contagens anteriores: `base 14/14`, `two 15/15`,
  `address 23/23`, `const 10/10`, `dispatch 11/11`.
  Arquivo: [clients.log](clients.log).

### Uma falha intermitente observada, registrada sem correção

Na primeira passagem dos cinco clientes em sequência imediata, `address`
parou em `pass=8 fail=1` com `multi_close status=-5 steps=8` (EIO no
fechamento da sessão). Quatro execuções seguidas depois disso deram
`pass=23 fail=0`, e a passagem completa final também. Não foi reproduzida e
não foi investigada; fica registrada como intermitente observada, não como
ruído descartado. Não há indício de que tenha relação com as mudanças desta
sessão — `address` exercita o caminho SGPU nativo, não o overlay RADV — mas
isso é uma observação, não uma conclusão.

## Uma correção de lowering, não um hack

O caso `1×1×1` falhava em `load_ssbo outside the observed shape`. O motivo,
lido do dump de NIR e não adivinhado: com um único invocation o NIR dobra o
índice para zero, e o offset chega como `mov %desc.z` em vez de
`iadd(%desc.z, escala)`. São a mesma coisa — offset constante zero a partir da
base do buffer — e o lowering já aceitava a segunda forma. O `mov` passou a
reconhecer a primeira, e passou a recusar swizzles que antes copiava sem
verificar, o que era um buraco latente.

## Hashes

| Item | SHA-256 |
| --- | --- |
| `libvulkan_radeon.so` (ICD) | `2FB4466F2771BADF20934142EBE9FF35026F1E8DDC95F58F2DEFD221713697A6` |
| `0001-quasar-nir-shadow.patch` | `2556C76422A53D2BBE9FD3323865C187FBC7C91A74744567D907319954C5B18C` |
| `0002-quasar-940-profile.patch` | `A8390454FF201818513E5C67705BAF0C3DBA883C1EB6CD0F63D000431A7765AA` |
| `0003-quasar-compute-install.patch` | `2A38C05256A05C81D92AA4958CA256069FD02A408627CC2E580EF6F5C75D3F72` |
| `add1_64.spv` | `A3762ED559DAE9E66AFA6AEEED7DDDF2D0719DDABD46229EFA03477F38B2DD67` |

Fonte: `JimVulkan/radv-xclipse` em `b14b8774b8b139a6f11f0948e499ab8cef663d14`,
Mesa 26.2.1, NDK r29, `aarch64-linux-android34`, 846/846 ações de build.
glslang 16.6.0, arquivo com SHA-256
`82BF434E69B9BB4829DE7E2B4BC2C5E7A7861E53D66CF75E5CC70F5F694A8D9B`, igual ao
valor já fixado pelo script de build.

## Matriz classificada

`quasar/scripts/test-abi-device.sh` roda a matriz e classifica cada caso como
PASS, UNSUPPORTED ou FAIL. Um caso que deveria ser recusado mas instalou é
FAIL; UNSUPPORTED nunca vira PASS.

```
abi_device_matrix pass=8 unsupported=4 fail=0
```

Arquivo: [matrix.log](matrix.log).

## Reproduzir

```
# 1. ICD com o overlay
quasar\scripts\build-jim-radv-reference.ps1 `
    -SourceDirectory <checkout limpo em b14b877> `
    -OutputDirectory <fresh> `
    -GlslangDirectory <glslang-16.6.0>\bin `
    -QuasarSourceDirectory <repo>\quasar -ApplyQuasarOverlay `
    -Ndk C:\Users\usuario\android-ndk-r29 `
    -Python <python>\python.exe -PythonPackages <python>\Lib\site-packages `
    -Ninja <python>\Scripts\ninja.exe

# 2. Verificação de tipos do overlay, sem build do Mesa
sh quasar/scripts/check-radv-overlay.sh <source-com-overlay> cc

# 3. Testes host
quasar\scripts\build-isa-xir-host.ps1 -OutputDirectory <fresh>

# 4. Cliente Vulkan parametrizado e shaders
<ndk>\aarch64-linux-android34-clang.cmd -O2 -Wall -Wextra -Werror \
    -I<source>\include quasar\tools\vk-compute-matrix.c -o vkm -ldl
# para n em 1 32 64 128 256 512 1024: local_size_x = n a partir de
# quasar/tests/vk_add1.comp; mais quasar/tests/vk_add1_8x8.comp
glslangValidator -V --target-env vulkan1.1 -S comp <in>.comp -o spv/add1_<n>.spv

# 5. Matriz no aparelho
adb push libvulkan_radeon.so vkm spv /data/local/tmp/quasar-abi-20260920-01/
sh quasar/scripts/test-abi-device.sh /data/local/tmp/quasar-abi-20260920-01 \
    RQCWC05E23D adb

# 6. Clientes SGPU
<ndk>\clang.exe --target=aarch64-linux-android34 ... src/sgpu_config.c ... \
    tools/sgpu-{xirp-gpu,two-ssbo,address,const,dispatch}-client.c
adb shell ./<client> 0x13579bdf
```

## O que continua NÃO PROVADO

- Workgroups com extensão em Y ou Z. O bloqueio concreto é que
  `TIDIG_COMP_CNT > 0` faz o hardware pré-carregar `v1`/`v2`, e o emissor usa
  `v1` como registrador de endereço. Recusado, nunca aproximado.
- Grids com mais de um workgroup: exigem o workgroup ID, que o emissor não lê.
- wave32 em qualquer forma.
- Necessidade real de `MEM_ORDERED=0` e `IMAGE_OP=1`.
- Mais de dois descriptors, UBOs, offsets dinâmicos, LDS, scratch, barriers,
  atomics, controle de fluxo, e qualquer operação além de `load + iadd imm +
  store` de 32 bits.
- Conformance Vulkan. Nada aqui foi medido contra o CTS.
