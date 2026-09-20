# Quasar — estado atual

Atualizado em 2026-09-19. Este é o índice vigente; documentos com data no nome
são snapshots históricos e preservam o estado conhecido quando foram escritos.

## Resultado vigente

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
RADV e instala código Quasar de 65.536 bytes com execução até o primeiro
`s_endpgm` (`exec_size=72`). O gate exige exatamente wave64, bloco 64×1×1,
dois storage buffers em set 0 e a ABI de user SGPR observada. A configuração
instalada é registrada como `RSRC1=0x002c0000`, `RSRC2=0x00000006` e
`RSRC3=0x80000030`.

O RADV existente continua responsável por BO, VA, upload, residency, command
buffer, queue submit e espera. Não há um segundo winsys Quasar dentro do RADV.
O cache de shader é deliberadamente ignorado no modo install para impedir que
um binário ACO antigo mascare a prova.

## Regressões e limites

- Os testes host de ISA/XIR, constructor NIR e a suíte host curta passaram.
- Os cinco clientes SGPU atuais foram recompilados com NDK r29 e passaram no
  aparelho, incluindo fail-closed, equivalência de IB, rebind e guardas.
- O caminho ACO normal passou no mesmo ICD.
- A suíte histórica ampla ainda não está verde: 196 testes, 73 falhas e 28
  erros, principalmente por capturas binárias não versionadas e hashes CRLF
  antigos em um checkout LF. Isso é dívida de auditoria, não foi ocultado nem
  contado como aprovação.
- `dmesg` não é legível por este usuário. `logcat` não mostrou fault, reset ou
  hang de GPU nos testes, mas a visibilidade de kernel é limitada.
- O compilador continua restrito ao shader e ABI comprovados. Outros layouts,
  operações, tamanhos de workgroup, imagens, graphics, WSI e apresentação não
  são suportados.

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
| Compilador genérico | 5% |
| Integração RADV | 60% |
| Vulkan Compute | 35% |
| Graphics | 0% |
| WSI | 0% |
| Driver completo | 10% |

## Próximo critério de saída

Derivar `ac_shader_config` do programa emitido, incluir a identidade do backend
na chave de cache e generalizar o contrato um eixo por vez, sempre com teste
negativo e execução no S926B. O bloqueio principal não é mais winsys nem submit:
é remover a configuração fixa sem perder o gate fail-closed.
