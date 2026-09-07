# Estado atual do port — 2026-09-07

Este é o índice técnico vigente. Os relatórios de experimento preservam os
logs completos; capítulos anteriores que dizem “não demonstrado” são históricos
e devem ser lidos na data indicada.

## Último estágio comprovado

No SM-S926B (Xclipse 940, serial ADB `RQCWC05E23D`) foram comprovados:

```text
GEM_CREATE/GEM_MMAP → VA_MAP → BO_LIST_CREATE
→ IB COMPUTE ring 1 → DRM_IOCTL_AMDGPU_CS
→ seqno + WAIT_CS/fence → CACHESYNC para CPU → readback
```

O IB próprio contém estado compute, `DISPATCH_DIRECT` e `ACQUIRE_MEM`. Um
programa de compute compilado pelo ICD Samsung escreveu um valor controlado no
BO de saída. Quatro submits independentes passaram; um controle sem dispatch
teve fence concluído, mas nenhuma palavra alterada. O resultado é execução de
shader observável, não apenas `ioctl()==0`.

Depois, a saída foi movida para `0x300180000` e `0x400180000`, e o descritor
para `0x100150000`; todas as variantes passaram. Um descritor de 16 bytes
construído pelo probe também passou. O programa e sua metadata ainda usam o BO
capturado em `0x100040000` e convenções de USER_DATA não generalizadas.

## O que está confirmado

| Camada | Evidência atual |
| --- | --- |
| Identidade | DRM `sgpu`/amdgpu UAPI, device `0x73a0`, family 147, CU 12, wave 32; Vulkan Samsung `0x144d:0x02600200` |
| Memória/VM | BO GTT 64 KiB, CPU mmap, VA map/unmap; IB precisa de `READ|WRITE|EXECUTABLE` |
| BO list/chunks | Lista explícita de quatro BOs; chunks são array de ponteiros `uint64_t`; chunk IB 32 bytes |
| Queue | COMPUTE IP 1, instance 0, ring 1; rings reportados `0x7`, alinhamento IB 32/32 |
| Submit | CS raw/errno preservados, seqno retornado; `WAIT_CS` com prazo absoluto monotônico |
| Completion | Fence concluído (`status=0`) e CACHESYNC antes do readback |
| GPU effect | Exatamente uma palavra escrita; guardas intactas; valores `DEADBEEF`, `13579BDF`, `2468ACE0` |
| Shader path | Programa e descritor capturados do submit Samsung; bytes do programa preservados e executados |
| Relocação parcial | Saída e descritor relocados nos endereços testados; descritor mínimo sintetizado |

## O que foi refutado ou permanece aberto

- R/W sem X no IB não é suficiente: a primeira tentativa causou `ECANCELED`,
  reset de contexto e fault em `0x08000000`. Acrescentar apenas X resolveu.
- `CS_SUBMIT` retornar zero não prova execução; os testes exigem fence e efeito
  de memória. Syncobj sinalizado pela CPU continua não sendo fence de GPU.
- Não foi demonstrado que Xclipse é AMD/GFX10 em ISA, apesar dos nomes e IDs da
  superfície UAPI. Os nomes de registradores são correlação do source Samsung,
  não prova de compatibilidade AMD genérica.
- Não há compilador ACO/NIR para Xclipse, relocação de código/metadata geral,
  shader produzido por um compilador independente, shader em cold boot,
  rendering, WSI, ou integração RADV/Eden.
- Dmesg não foi acessível ao usuário shell; logcat filtrado não trouxe diagnóstico
  GPU útil. “Sem fault” significa apenas consultas UAPI antes/depois de cada
  contexto bem-sucedido.

## Artefatos principais

- [Shader e dispatch](../data/devices/SM-S926B/2026-09-07-shader-01/RESULTS.md)
- [Relocação e descritor](../data/devices/SM-S926B/2026-09-07-relocation-01/RESULTS.md)
- [CS/IB inicial](../data/devices/SM-S926B/2026-09-07-cs-01/RESULTS.md)
- [Probe shader](../radv-xclipse940/tools/sgpu-shader-probe.c)
- [Construtor de IB](../radv-xclipse940/tools/sgpu-shader-ib.h)
- [Capturador de ioctls](../radv-xclipse940/tools/sgpu-capture-ioctl.c)
- [Auditorias](../radv-xclipse940/tests/test_shader_evidence.py) e
  [relocação](../radv-xclipse940/tests/test_relocation_evidence.py)

Os três auditores de evidência somam 17 testes direcionados,
todos aprovados. A descoberta automática de toda a pasta ainda inclui testes
históricos que exigem argumentos do script ou caminhos legados; isso não invalida
os auditores direcionados e está registrado como manutenção separada.

## Próximo bloqueio técnico

Separar a metadata apontada por `USER_DATA1`, identificar quais bytes do BO de
programa são código versus dados, e testar a relocação do programa com todos os
ponteiros ajustados. Em paralelo, variar uma operação simples do GLSL e comparar
as capturas para obter uma correlação limitada de instruções. Só depois disso
avaliar um backend NIR/ACO. Cada variação deve alterar uma hipótese por vez e
manter o protocolo de fence/readback/recovery.

## Reprodução

Os scripts `build-reference.ps1` e `build-shader.ps1` recusam diretórios de saída
existentes. Os relatórios listam VAs, BO handles, lista, chunks, IP/ring, fence,
timeout, retornos brutos, contexto, faults e hashes. Experimentos novos devem
usar diretório local/remoto e labels novos; nenhum artefato anterior deve ser
sobrescrito.
