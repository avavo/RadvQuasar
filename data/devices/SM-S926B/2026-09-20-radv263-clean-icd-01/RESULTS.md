# 2026-09-20 — Mesa 26.3.0-devel: validação completa do ICD reconstruído em worktree limpo

## O que este relatório fecha

O rebuild do ICD Mesa 26.3.0-devel (commit oficial `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`,
patch materializado `0001-xclipse940-quasar.patch`, aplicado com `git apply --check`
em um worktree limpo) tinha `requiresDeviceValidation: true` no manifesto de build.
Este relatório fecha essa exigência: **tudo abaixo rodou no SM-S926B com esse ICD**.

Base anterior: JimVulkan/radv-xclipse b14b877 sobre Mesa 26.2.1
([2026-09-20-radv-quasar-abi-01](../2026-09-20-radv-quasar-abi-01/RESULTS.md)).

## Matriz classificada no aparelho

`quasar/scripts/test-abi-device.sh`, mesmo script da rodada anterior:

```
=== DISPATCH (one workgroup, wave64 unless stated) ===
PASS        1x1x1   wave64  exec_size=64 rsrc3=0x80000020
UNSUPPORTED 1x1x1   driver wave  -- program and pipeline wave size disagree
PASS        32x1x1  wave64  exec_size=72 rsrc3=0x80000030
UNSUPPORTED 32x1x1  driver wave  -- program and pipeline wave size disagree
PASS        64x1x1  exec_size=72 rsrc3=0x80000030
UNSUPPORTED 64x1x1  wave32 forced  -- program and pipeline wave size disagree
PASS        128x1x1  exec_size=72 rsrc3=0x80000030
PASS        256x1x1  exec_size=72 rsrc3=0x80000030
PASS        512x1x1  exec_size=72 rsrc3=0x80000030
PASS        1024x1x1  exec_size=72 rsrc3=0x80000030
PASS        8x8x1  exec_size=92 rsrc3=0x80000030

=== ACO must still work in the same ICD ===
PASS        ACO independently compiles the 8x8x1 shader

abi_device_matrix pass=9 unsupported=3 fail=0
```

As três recusas são deliberadas (wave size de programa e pipeline discordam);
`fail=0`. A matriz anterior, sobre 26.2.1, era `pass=8 unsupported=4 fail=0`:
o caso `8×8×1` saiu de UNSUPPORTED (recusado por usar Y) para PASS
(suporte a IDs X/Y empacotados), e uma recusa wave32 a menos pela mesma razão.

Arquivo: [matrix.log](matrix.log).

## 8×8×1 — IDs locais X/Y empacotados, provado no ICD 26.3

```
radv_quasar_install rc=0 program_installed=1 aco_compiled=0 compiler=quasar
  exec_size=92 first_words=b080400a,bf840003 rsrc1=0x002c0000 rsrc2=0x00000806
  rsrc3=0x80000030 config=derived num_vgprs=2 num_sgprs=8 user_sgprs=3
  block=8x8x1 wave=64 abi=2 codegen=2 cached=1
readback lanes=64 wrong=0 guard_violations=0 first=00001001 last=00001430
```

`RSRC2=0x00000806` é `TIDIG_COMP_CNT=1`: o hardware pré-carrega os IDs X/Y
empacotados em `v0`, e o emissor extrai com os opcodes lidos do binário ACO
executado nesta mesma peça (`lshr 10`, `and 7`, `lshl_add`), não por analogia
com o 920. O endereço continua em `v0` e o dado em `v1` sob o contrato do
alocador (a janela fixa `v1=address` foi removida; a atribuição agora é do
alocador, que neste kernel escolheu `v0` para o endereço).

Arquivo: [8x8.log](8x8.log).

## Cache — as duas direções seguem fechadas no 26.3

Protocolo de cinco passos com `MESA_SHADER_CACHE_DIR` persistente, cache
habilitado (sem `MESA_SHADER_CACHE_DISABLE`):

| Passo | Ambiente | Observado |
| --- | --- | --- |
| 1 | ACO, cache frio | compila, PASS |
| 2 | ACO, cache quente | hit `compiler=aco exec_size=48 rsrc1=0x002c0001 rsrc3=0x00000000` |
| 3 | Quasar, com entrada ACO presente | **recompila** pelo Quasar (`program_installed=1 aco_compiled=0`), não usa a entrada ACO |
| 4 | Quasar, cache quente | hit `compiler=quasar exec_size=72 rsrc3=0x80000030 config=derived` |
| 5 | ACO, com ambas presentes | hit `compiler=aco`, não a entrada Quasar |

Arquivo: [cache.log](cache.log).



## Mudança de comportamento ACO entre 26.2.1 e 26.3.0 — RSRC1 bit 30

Registrado porque o log da rodada 26.2.1 mostrava o ACO desta peça com
`rsrc1=0x402c0001` (`MEM_ORDERED=1`); nesta rodada o mesmo shader ACO
mostra `rsrc1=0x002c0001` (`MEM_ORDERED=0`) e continua correto.

- **OLD BASE** (Mesa 26.2.1): `radv_postprocess_binary_config()` setava
  `S_00B848_MEM_ORDERED(radv_mem_ordered(gfx_level))` — incondicionalmente 1
  para GFX10.x–GFX11.x.
- **MESA 26.3.0** (snapshot `e1f3f372`): o mesmo caso usa
  `S_00B848_MEM_ORDERED(config->mem_ordered)` — o valor passa a vir do
  compilador. O ACO (`aco_insert_waitcnt.cpp`) inicia
  `config->mem_ordered = false` e só o levanta num padrão misto de waits de
  memória; shaders compute simples ficam com bit 30 = 0. A definição do
  registrador (`gfx103.json`, bit 30 = `MEM_ORDERED`) não mudou.
- **IMPACT**: nenhum no caminho Quasar — o `ac_shader_config` do Quasar é
  derivado de forma independente (Tarefa 1) e o Quasar sempre lançou
  `MEM_ORDERED=0`. O delta é só no binário ACO de controle.
- **FIX**: nenhum necessário; registrado, não corrigido.
- **HARDWARE VALIDATION**: passo 2 do protocolo de cache acima — ACO com
  `rsrc1=0x002c0001`, 64/64 corretos, guardas intactas, no S926B.

## Hashes

| Item | SHA-256 |
| --- | --- |
| `libvulkan_radeon.so` (ICD, worktree limpo 26.3) | `FB64FFA78C22A9BD6C585201A830F4A40242FAF83AFD764827BFC30E3B17C1F3` |
| `vkm` | `C9B8E0D98A999FE1CB262702181431CBB8E7EFDF8799D121F449C0FA28937826` |
| `add1_64.spv` | `A3762ED559DAE9E66AFA6AEEED7DDDF2D0719DDABD46229EFA03477F38B2DD67` |
| `add1_8x8.spv` | `869C1E622CE1A34EEBB7208AD6BD1E30349F7125A84817A206906B2F0FFA58D3` |
| `0001-xclipse940-quasar.patch` | `4AA4D57590C0E1AF07DAEEE2FBB712017FBE69900D5E9C3F7912506E428A0D4A` |
| `matrix.log` | `49BEA2475417D3549FF53E217AD7F10A9AA08E41008F31F181948835681D084C` |
| `cache.log` | `255B66679128771C18AE04CEA801F6C4C04395D77A13D9FBC35A9DC5E4FDEE65` |
| `8x8.log` | `CEBB97BB093E1349A547C959090DEF096E0113792F3FD22B9BEBAB113478DCBD` |

`add1_64.spv` tem o mesmo hash da rodada anterior: o shader não mudou; o que
mudou é a base Mesa, o patch e o ICD. Fonte Mesa: snapshot oficial
26.3.0-devel `e1f3f372` (a tag 26.3.0 ainda não existe no upstream — ver
[radv-integration/mesa-26.3-devel/README.md](../../../../quasar/radv-integration/mesa-26.3-devel/README.md)),
NDK r29, `aarch64-linux-android34`, glslang 16.6.0
(`82BF434E69B9BB4829DE7E2B4BC2C5E7A7861E53D66CF75E5CC70F5F694A8D9B`).

## Reproduzir

```sh
# device dir
adb shell mkdir -p /data/local/tmp/quasar-abi-20260920-02/spv
adb push libvulkan_radeon.so /data/local/tmp/quasar-abi-20260920-02/libvulkan_radeon_abi.so
adb push vkm /data/local/tmp/quasar-abi-20260920-02/vkm
adb push spv/ /data/local/tmp/quasar-abi-20260920-02/spv/
adb shell chmod -R +x /data/local/tmp/quasar-abi-20260920-02

# matriz classificada
sh quasar/scripts/test-abi-device.sh /data/local/tmp/quasar-abi-20260920-02 \
    RQCWC05E23D adb

# cache: 5 passos com MESA_SHADER_CACHE_DIR=./cache, alternando
# RADV_QUASAR_INSTALL=1 e não, conforme cache.log
```

O ICD é o do build de verificação em worktree limpo
(`build-mesa263-patch-verify-02`), cujo manifesto de build agora está
satisfeito em `requiresDeviceValidation`/`gpuTested`.

## O que continua NÃO PROVADO neste build

- Workgroups com extensão em Z (`TIDIG_COMP_CNT=2`), e Y/Z separados.
- Grids com mais de um workgroup (workgroup ID).
- wave32.
- UBOs, offsets dinâmicos, arrays de descriptors, LDS, scratch, barriers,
  atomics, controle de fluxo, imagens, graphics, WSI, CTS.
