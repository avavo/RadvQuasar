# Quasar — estado atual

Atualizado em 2026-09-20. Este é o índice vigente; documentos com data no nome
são snapshots históricos e preservam o estado conhecido quando foram escritos.

## Resultado vigente (2026-09-20)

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

- Os testes host de ISA/XIR, constructor NIR e a suíte host curta passaram.
  O novo `test_config` reproduz as três palavras lançadas e cobre 72
  positivos e 26 negativos.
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
  aparelho). Y e Z continuam recusados: `TIDIG_COMP_CNT > 0` faria o hardware
  pré-carregar `v1`/`v2`, e o emissor usa `v1` como registrador de endereço.
  Esse é o bloqueio concreto, não uma escolha de política.
- Grids com mais de um workgroup continuam fora: exigem o workgroup ID, que o
  emissor não lê e o gate recusa.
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

Os três itens do critério anterior — derivar `ac_shader_config`, colocar a
identidade do backend na chave de cache e generalizar o eixo de workgroup —
estão fechados e validados no S926B.

O gargalo agora é o **emissor**, não a ABI. Concretamente:

1. **Alocação de registradores.** O emissor tem uma janela fixa de dois VGPRs
   e usa `v1` como registrador de endereço. Isso é o que impede workgroups em
   Y/Z (o hardware pré-carregaria `v1`/`v2` com os thread ids) e o que vai
   impedir qualquer expressão com mais de dois valores vivos. Nada acima dele
   avança sem isso.
2. **Conjunto de ALU.** Hoje só existe `iadd` com imediato, e o domínio do
   imediato é `{1}` mais `2` no offset zero. Sub, mul, shifts, bitwise,
   comparações e select não existem, e cada um precisa de encoding com
   evidência, não de analogia.
3. **Controle de fluxo.** Um único bloco básico. Sem branches não há `if`,
   e sem `if` não há nada além de kernels lineares.

A ordem continua a mesma: registradores → ALU → recursos → CFG → barriers.
Não começar graphics nem WSI.
