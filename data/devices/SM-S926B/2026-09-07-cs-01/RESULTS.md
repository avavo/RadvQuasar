# Primeiro CS com efeito GPU verificável — 2026-09-07

## Resultado e ponto de parada

**BO → VA_MAP → BO_LIST → IB → CS_SUBMIT → fence/WAIT_CS → CPU readback
comprovado no SM-S926B (Xclipse 940), em quatro submits bem-sucedidos.**
É execução de `WRITE_DATA` pelo command processor, não execução de shader,
nem RADV/Vulkan/ACO/WSI funcionando. O próximo bloqueio é obter e validar um
shader mínimo e o estado de dispatch específico SGPU, a partir do source/capturas,
sem inferir ISA pelo ID ou pelo nome `gfx_v10_0`.

Estado herdado: memória nativa/importada, VA_MAP/UNMAP e sincronização CPU
validadas em [2026-09-06](../2026-09-06-bringup/RESULTS.md). Faltavam lista/chunks,
IB com origem conhecida e fence associado a efeito de memória. Nenhuma análise
geral ou substituição de source/vendor foi feita. Os artefatos P5.06/P5.07
mencionados na conversa não foram localizados nesta sessão; não são evidência
direta destes resultados.

## Experimentos, uma hipótese por vez

| Captura | Mudança / controle | Resultado |
| --- | --- | --- |
| [prepare.log](prepare.log) | IB e saída R/W, sem submit | BO/VA/lista/cache e controle CPU passaram |
| [submit-01.log](submit-01.log) | Primeiro submit, IB R/W | CS raw=0, seqno=1; WAIT raw=-1 errno=125 ECANCELED; reset=3, state2=1, fault_count=1 em VA 0x08000000; **falhou** |
| [prepare-exec.log](prepare-exec.log) | Apenas acrescentar X ao VA do IB | Preparação passou; contexto novo sem fault/reset |
| [submit-02-exec.log](submit-02-exec.log) | Mesmo payload, IB R/W/X | Fence concluído e readback 0xDEADBEEF |
| [submit-03-value.log](submit-03-value.log) | Apenas valor do WRITE_DATA | Fence concluído e readback 0x13579BDF |
| [submit-04-value.log](submit-04-value.log) | Apenas valor do WRITE_DATA | Fence concluído e readback 0x2468ACE0 |
| [submit-05-repeat.log](submit-05-repeat.log) | Repetição 0xDEADBEEF | Fence concluído e readback correto |

Cada execução usa processo/FD/contexto/BOs novos. Nos quatro sucessos:
CS raw=0/errno=0, WAIT raw=0/errno=0/status=0; exatamente uma palavra alterada,
16.383 palavras de guarda intactas; hangs=0/reset=0/state2_flags=0/fault_count=0
antes e depois. A CPU inicializa a saída com 0xCAFEDEAD; o valor esperado é
escrito pela CPU somente no BO do IB. O probe compara toda a saída antes do CS.
Isso, junto com o fence e os três valores, distingue execução de mera aceitação
do ioctl ou de readback da inicialização CPU.

Refutado neste caminho: R/W sozinho é suficiente para buscar o IB. A única
mudança entre os binários 01 e 02 foi `AMDGPU_VM_PAGE_EXECUTABLE` no IB.
O fault no primeiro endereço do IB é compatível com proteção de execução;
não temos o registrador detalhado de causa do fault para afirmar seu bit exato.
Não foi necessário preamble, shader, BO_HANDLES inline, page-directory userspace
ou SYNCOBJ_OUT para este WRITE_DATA. Isso não garante o mesmo para dispatch.

## ABI e parâmetros efetivamente exercitados

| Campo | Valor |
| --- | --- |
| Contexto | 1 por FD novo; prioridade normal; flags CS=0 |
| BO IB | handle=1; 64 KiB GTT CPU_ACCESS_REQUIRED; VA=0x08000000; alinhamento=4096; VA flags=0xE no sucesso |
| BO saída | handle=2; 64 KiB; VA=0x08010000; VA flags=0x6 |
| Destino WRITE_DATA | VA=0x08010040, palavra 16 |
| BO list | handle=1; entradas 1:prioridade0 e 2:prioridade0; tamanho de entrada=8 |
| IB | VA=0x08000000; 1024 bytes/256 DWORDs; flags=0 |
| IP / instance / ring | COMPUTE=1 / 0 / 0; available_rings=0x7; alinhamentos consultados=32/32 |
| Chunks | 1; array de ponteiros uint64_t; chunk_id=1, length_dw=8; struct IB=32 bytes |
| Fence | CS.out.handle=seqno1; WAIT_CS com mesmo contexto/IP/instance/ring/seqno; sem syncobj |
| Timeout | prazo absoluto CLOCK_MONOTONIC + 2 s; proteção externa `timeout 15`; nenhuma expiração observada, mas primeiro WAIT cancelado |
| Cache | GEM_OP_CACHESYNC op=7; IB para GPU flags=0x700; saída para GPU=0xF00 e CPU=0xF01; BO inteiro |
| Ioctls | BO_LIST=0xC0186443; CS=0xC0186444; WAIT_CS=0xC0206449; GEM_OP=0xC0106450 |

Os logs registram todos os DWORDs, endereços CPU dos chunks, retornos brutos e
errno. Payload: `C0033700 00100500 08010040 00000000 <valor>`, seguido de 251
DWORDs `FFFF1000`. A adaptação foi baseada em código Samsung, não em IDs AMD:

- `vendor/SM-S926B-opensource/SM-S926B_16_Opensource/Kernel/kernel/drivers/gpu/drm/samsung/gpu/sgpu/gfx_v10_0.c`:
  `gfx_v10_0_ring_test_ib` (linha 3851), WRITE_DATA/WR_CONFIRM, fence e readback;
  tabela compute usa esse autoteste, align_mask=0xFF e NOP correspondente.
- Mesmo diretório: `soc15d.h` fornece os macros incluídos pelo probe;
  `amdgpu_ring.c:amdgpu_ring_generic_pad_ib` fundamenta o padding.
- `amdgpu_cs.c`: parser copia array de ponteiros; adiciona PD à validação;
  submit retorna seqno e WAIT_CS verifica fence/erro. Não é handle de syncobj.
- `amdgpu_gem.c:amdgpu_gem_va_map_flags`: EXECUTABLE vira PTE_EXECUTABLE;
  `amdgpu_gem_timeout` usa `ktime_get`, compatível com CLOCK_MONOTONIC;
  GEM_OP_CACHESYNC define a transição de cache usada.

## Evidência, reprodução e limites

Builds preservados em `radv-xclipse940/build-cs-20260907-01` e `-02`, ambos com
manifest de hashes, compilador/flags/headers e snapshot do fonte do probe.
SHA256 dos executáveis:

- 01, falha R/W: `CF41CB30793F109D12B3894451F8EA7FECA33879A6083F42D42966952AC84008`
- 02, sucesso R/W/X: `9764FD2867E36DD0B5C3D8D4214BE8143E6EB39DCE98BC5351095AE62E38AB31`

NDK r27/API34, -Wall/-Wextra/-Werror e análise estática Clang sem diagnóstico.
ADB serial RQCWC05E23D, Android16 S926BXXSHDZH3, kernel6.1.157, shell sem root.
[preflight.log](preflight.log) e [postflight.log](postflight.log) registram
identidade/data/uptime. Diretórios remotos preservados:
`/data/local/tmp/radv-cs-20260907-01` e `-02`.

Todos os logs têm JSON adjacente com comando, início/fim UTC, exitCode e hash.
Dmesg foi negado antes/depois; buffer kernel do logcat não retornou conteúdo.
Logcat filtrado após falha e sucessos não expôs diagnósticos GPU úteis.
Portanto **não** se afirma ausência global de resets/faults: o primeiro contexto
registrou um reset, e os contextos seguintes ficaram limpos nas consultas UAPI.
Não houve reboot manual nem mudança em SELinux. Após o cancelamento, o probe não
executou unmap/free explícitos; a liberação do FD deixou retirement a cargo do KMD.
Nos sucessos todos os ioctls de limpeza passaram; vazamentos não foram medidos.

Foi corrigido um problema da captura: saída vazia de logcat não criava arquivo,
fazendo Get-FileHash falhar. A tentativa `kernel-logcat-before` não gerou artefato;
`kernel-logcat-before-v2` preserva a captura vazia com hash/exit0. Nenhum log
existente foi sobrescrito. O teste de evidências valida os hashes e invariantes,
mas não substitui o hardware.

## Retomada exata (supersedida)

Usar o binário 02 como baseline conhecido, não repetir o caso R/W que já resetou.
O experimento seguinte foi concluído no relatório de [shader conhecido](../2026-09-07-shader-01/RESULTS.md),
seguido pela [relocação de saída/descritor](../2026-09-07-relocation-01/RESULTS.md).
Não há ainda integração desta prova ao winsys RADV, suporte ACO demonstrado,
validação Vulkan independente ou aplicação Eden funcionando.
