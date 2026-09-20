# Quasar — estado atual

Atualizado em 2026-09-20. Este é o índice vigente; documentos com data no nome
são snapshots históricos e preservam o estado conhecido quando foram escritos.

## Resultado vigente (2026-09-20, P6b): ALU inteira medida no aparelho

**PROVADO NO S926B:** nove operações inteiras executam com controle ACO do
mesmo SPIR-V no mesmo ICD e saída idêntica — `sub`, `and`, `or`, `xor`,
`min`, `max`, `shl`, `lshr`, `ashr`. Cada opcode foi lido de um binário ACO
compilado neste aparelho (`RADV_QUASAR_DUMP_ACO=1`), um shader por operação.
Matriz `p6_device_matrix pass=11 unsupported=0 fail=0`, sem regressão na
matriz P5.

- [Relatório ALU](../data/devices/SM-S926B/2026-09-20-p6-02-alu/RESULTS.md)

**Decodificado mas não implementado:** `not` (VOP1 `0x37`), `mul` (VOP3
`0x32c`), `compare`+`select` (VOPC `0x49` + VOP2 `0x01`, usa VCC).

## Resultado anterior (2026-09-20, P6): o allocator saiu do host

**PROVADO NO S926B:** o backend deixou de ser um pipeline de forma fixa. O
frontend NIR e o encoder passaram a emitir instrução a instrução, e o
allocator de registradores entregue no P5 — que era correto mas inalcançável,
porque nenhum estágio conseguia produzir mais que um punhado de valores —
passou a ser usado por kernels reais:

| Kernel | XIR | VGPRs | Recursos | Resultado |
| --- | --- | ---: | ---: | --- |
| `C[i] = A[i] + B[i] + 1` | 8 instr, 2 loads, 2 adds | 3 | 3 | 64/64 correto |
| `C[i] = 2A[i] + 2B[i] + 1` | 10 instr, 2 loads, 4 adds | 4 | 3 | 64/64 correto |

Nos dois casos o ACO compilou o mesmo SPIR-V no mesmo ICD e produziu saída
idêntica palavra por palavra — ACO como **controle**, nunca como substituto.
`num_vgprs` 3 e 4 são derivados da alocação; `v_add_nc_u32` com dois VGPRs
distintos e o slot 2 de descriptor (`s[8:11]`) executaram pela primeira vez.

A matriz P5 completa continua `pass=9 unsupported=3 fail=0`, com `exec_size` e
`RSRC3` idênticos — os programas provados seguem byte a byte iguais apesar da
reescrita do encoder.

- [Relatório P6](../data/devices/SM-S926B/2026-09-20-p6-01/RESULTS.md)
- [Tabela de aceitação/rejeição do NIR](../quasar/docs/nir-acceptance.md)

**Próximo gargalo:** encoding de ALU medido neste aparelho, um opcode por vez.
A estrutura deixou de ser o limite; o que falta para `isub`/`and`/`or`/`xor`/
compare/select são os campos de operando lidos do próprio SM-S926B.

## Resultado anterior (2026-09-20, P5)

**PROVADO NO S926B, no ICD reconstruído em worktree limpo sobre o snapshot
oficial Mesa `26.3.0-devel` `e1f3f372`:** a base RADV foi atualizada (a tag
26.3.0 ainda não existe no upstream; o delta Xclipse+Quasar está materializado
em [um patch reproduzível](../quasar/radv-integration/mesa-26.3-devel/README.md))
e o pipeline completo passou de novo no aparelho:

- Matriz classificada **`pass=9 unsupported=3 fail=0`** — blocos
  1/32/64/128/256/512/1024 em X e **`8×8×1` PASS**: o Xclipse 940 entrega os
  IDs locais X/Y empacotados em `v0` (`RSRC2=0x00000806`,
  `TIDIG_COMP_CNT=1`), com extração por opcodes lidos do binário ACO
  executado nesta peça; `config=derived num_vgprs=2`, 64/64 corretos, zero
  violações de guarda. As três recusas restantes são wave-size deliberadas.
- **Alocador de registradores** (Tarefas 5–6): alocação virtual→VGPR com
  lifetimes, reuso, reservas explícitas e `spill=UNSUPPORTED`; o papel fixo
  `v1=address` foi removido
  (`xirp_ra_unit=PASS positives=8 negatives=2 address_fixed_v1=0`).
- **Cache** sem contaminação nas duas direções, protocolo de cinco passos com
  cache persistente no aparelho.
- **Controle ACO** passando no mesmo ICD. Delta ACO 26.2.1→26.3.0 registrado:
  o `RSRC1` do ACO perdeu o bit 30 (`MEM_ORDERED`), medido no aparelho
  (`rsrc1=0x002c0001`, 64/64 corretos); nenhum impacto no caminho Quasar.

- [Relatório completo, logs e hashes](../data/devices/SM-S926B/2026-09-20-radv263-clean-icd-01/RESULTS.md)
- [Port Mesa 26.3-devel](../quasar/radv-integration/mesa-26.3-devel/README.md)
- [Contrato ABI RADV ↔ Quasar](../quasar/docs/radv-quasar-abi.md)

## Resultado anterior (2026-09-20, base Mesa 26.2.1)

**PROVADO NO S926B:** a configuração de lançamento deixou de ser fixa. O

`ac_shader_config` é derivado do programa emitido, do layout do pipeline e de
constantes de perfil nomeadas, e a prova é que shaders diferentes produzem
configurações diferentes e executam:

| Bloco | `num_vgprs` | `exec_size` | `RSRC3` | Resultado |
| --- | ---: | ---: | --- | --- |
| `1×1×1` | 1 | 64 | `0x80000020` | 1/1 correto |
| `64×1×1` | 2 | 72 | `0x80000030` | 64/64 correto |

Workgroups `1, 32, 64, 128, 256, 512, 1024 × 1 × 1` executaram com
`wrong=0 guard_violations=0`. `8×8×1` e wave32 falham fechado. O cache voltou
a ficar ativo em modo install, com a identidade do backend na chave; uma
entrada ACO não satisfaz uma busca Quasar e vice-versa, medido com o binário
devolvido identificado no log.

- [Relatório ABI/config genéricos](../data/devices/SM-S926B/2026-09-20-radv-quasar-abi-01/RESULTS.md)
- [Manifesto e hash do ICD](../data/devices/SM-S926B/2026-09-20-radv-quasar-abi-01/manifest.json)
- [Contrato ABI RADV ↔ Quasar](../quasar/docs/radv-quasar-abi.md)

## Resultado anterior (2026-09-19)

**PROVADO NO S926B:** uma aplicação Vulkan real criou e submeteu o shader
`B[id] = A[id] + 1` pelo caminho:

```text
Vulkan → RADV → NIR explicit-IO → Quasar → binary/config RADV
       → COMPUTE_PGM_* → Xclipse 940
```

O teste usa dois SSBOs, 64 lanes e guardas. O log prova
`program_installed=1`, `compiler=quasar`, `aco_compiled=0`, criação do pipeline,
`vkQueueSubmit`, `vkQueueWaitIdle`, 64/64 valores corretos e zero violações de
guarda. O programa instalado tem digest `0x712c88d204ca0b4a`; a primeira palavra
no upload RADV é a primeira palavra emitida pelo Quasar. Duas execuções
independentes passaram.

O caminho é opt-in por `RADV_QUASAR_INSTALL=1`. Um shader fora do subconjunto
foi recusado com `-ENOTSUP`, `program_installed=0`, `aco_compiled=0` e sem
fallback silencioso. Sem a opção, o mesmo ICD preservou e passou pelo ACO
normal.

- [Relatório Vulkan/RADV/Quasar no S926B](../data/devices/SM-S926B/2026-09-19-radv-quasar-install-01/RESULTS.md)
- [Manifesto e hash do ICD](../data/devices/SM-S926B/2026-09-19-radv-quasar-install-01/manifest.json)
- [Build anterior do hook shadow](../data/devices/SM-S926B/2026-09-19-radv-shadow-build-01/RESULTS.md)
- [Ponte direta NIR/programa](../data/devices/SM-S926B/2026-09-19-radv-shadow-bridge-gpu-01/RESULTS.md)

## Fechamento da ABI mínima

O overlay cria um `radv_shader_binary_legacy`, preserva o layout esperado pelo
RADV e instala código Quasar de 65.536 bytes com execução até `s_endpgm`. O
`exec_size` agora é reportado pelo encoder e conferido contra o terminador
antes do upload.

O gate deixou de ser uma comparação literal com o primeiro kernel. O layout de
user SGPR, descriptors e workgroup vem do passe de argumentos do RADV; o que o
programa exige vem do encoder; `sgpu_compute_config_derive()` produz
`RSRC1/2/3` a partir dos dois mais as constantes de perfil do Xclipse 940, ou
nomeia o motivo da recusa. O RADV e o Quasar derivam independentemente quais
valores de lançamento o shader consome e precisam concordar exatamente nas
duas direções. Cada bit das três palavras está documentado em
[radv-quasar-abi.md](../quasar/docs/radv-quasar-abi.md).

O RADV existente continua responsável por BO, VA, upload, residency, command
buffer, queue submit e espera. Não há um segundo winsys Quasar dentro do RADV.
O cache de shader deixou de ser ignorado: a identidade do backend (modo
install, versão de ABI, versão de codegen, digest do perfil) entra no hash do
pipeline, e as duas direções da contaminação ACO↔Quasar foram medidas no
aparelho.

## Regressões e limites

*(A lista abaixo reflete o marco da manhã, base Mesa 26.2.1; os itens já
superados pelo marco P5 estão marcados.)*

- Os testes host de ISA/XIR, constructor NIR e a suíte host curta passaram.
  O `test_config` reproduz as três palavras lançadas; no P5 a suíte ficou
  78/24 e o novo `test_xirp_ra` cobre o alocador (8/2, spill UNSUPPORTED,
  `address_fixed_v1=0`).
- Os cinco clientes SGPU atuais foram recompilados com NDK r29 e passaram no
  aparelho, incluindo fail-closed, equivalência de IB, rebind e guardas.
  Uma falha intermitente de `address` (`multi_close status=-5`) foi observada
  uma vez e não reproduzida em cinco execuções seguintes; está registrada em
  [2026-09-20-radv-quasar-abi-01](../data/devices/SM-S926B/2026-09-20-radv-quasar-abi-01/RESULTS.md).
- O caminho ACO normal passou no mesmo ICD, inclusive para um shader que o
  Quasar recusa.
- A suíte histórica ampla ainda não está verde: 196 testes, 73 falhas e 28
  erros, principalmente por capturas binárias não versionadas e hashes CRLF
  antigos em um checkout LF. Isso é dívida de auditoria, não foi ocultado nem
  contado como aprovação.
- `dmesg` não é legível por este usuário. `logcat` não mostrou fault, reset ou
  hang de GPU nos testes, mas a visibilidade de kernel é limitada.
- O eixo de workgroup foi generalizado em X (1 a 1024 lanes, provado no
  aparelho). No P5, `8×8×1` também passou (X/Y empacotados em `v0`).
  Z e Y/Z separados continuam recusados — agora o limite é o emissor, que
  ainda não lê/extrai os ids com `TIDIG_COMP_CNT=2`; o antigo bloqueio
  `v1=address` foi resolvido pelo alocador.
- Grids com mais de um workgroup continuam fora: exigem o workgroup ID, que o
  emissor não lê e o gate recusa. *(Ainda vigente no P5.)*
- wave32 continua fora. Blocos de até 32 invocações exigem
  `VK_EXT_subgroup_size_control` com `requiredSubgroupSize=64`, senão o RADV
  escolhe wave32 e a instalação falha fechado.
- O conjunto de operações continua sendo `load + iadd imediato + store` de 32
  bits sobre até dois SSBOs. UBOs, offsets dinâmicos, arrays de descriptors,
  LDS, scratch, barriers, atomics, controle de fluxo, imagens, graphics, WSI e
  apresentação não são suportados.

## Progresso por frente

As porcentagens abaixo são **estimativas de marco de engenharia**, não
conformidade Vulkan ou CTS.

| Frente | Progresso |
| --- | ---: |
| GPU/UAPI | 100% |
| Memória/VM | 100% |
| Submission/fence | 100% |
| Execução GPU | 100% |
| Relocations | 90% |
| API do backend | 85% |
| Pipeline | 80% |
| Emitter/XIR | 55% |
| SPIR-V/NIR | 45% |
| Compilador Xclipse | 30% |
| Compilador genérico | 10% |
| Integração RADV | 70% |
| Vulkan Compute | 40% |
| Graphics | 0% |
| WSI | 0% |
| Driver completo | 10% |

## Próximo critério de saída

Os critérios anteriores — derivar `ac_shader_config`, colocar a identidade do
backend na chave de cache, generalizar o eixo de workgroup em X, atualizar a
base para Mesa 26.3.0-devel com validação no aparelho e implementar o
alocador de registradores com remoção do `v1` fixo — estão fechados e
validados no S926B.

O gargalo agora é a **generalização do emissor**, não a ABI nem os
registradores. Concretamente:

1. **Conjunto de ALU.** Hoje só existe `iadd` com imediato, e o domínio do
   imediato é `{1}` mais `2` no offset zero. Sub, mul, shifts, bitwise,
   comparações e select não existem, e cada um precisa de encoding com
   evidência, não de analogia.
2. **Y/Z separados e workgroup ID.** Z exige `TIDIG_COMP_CNT=2`; grids
   multi-workgroup exigem `TGID_*_EN`. Ambos agora são limites do emissor.
3. **Recursos.** UBOs, offsets dinâmicos, arrays de descriptors.
4. **Controle de fluxo.** Um único bloco básico. Sem branches não há `if`.

A ordem continua: ALU → múltiplos valores vivos → recursos → CFG → barriers.
Não começar graphics nem WSI.
