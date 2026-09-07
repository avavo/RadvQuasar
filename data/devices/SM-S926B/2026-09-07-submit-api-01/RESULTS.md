# API de submit reutilizável no S926B — 2026-09-07

## Objetivo e último estágio anterior

O estágio anterior já comprovava `BO → VA_MAP → BO_LIST → IB → CS_SUBMIT →
WAIT_CS/fence → CACHESYNC → CPU readback`, mas todo o ciclo estava dentro do
probe. Esta sessão extraiu o ciclo para `radv-xclipse940/src/sgpu_submit.c`, com
contrato em `include/sgpu_submit.h`; o probe e um segundo cliente chamam a mesma
função. O programa e o descritor são memória emprestada do chamador durante a
chamada. Cada chamada abre seu próprio render node, contexto, quatro BOs e lista.

## Confirmado no hardware

Builds NDK AArch64/API34, compilados com `-Wall -Wextra -Werror` e análise
estática:

- probe com API: SHA-256 `A3FEBCD5FFEE9CD3CBBA6895F27A81F1A6140EB9E622A94457ABDE46FBC76B76`;
- cliente de chamadas repetidas: SHA-256
  `15E14C0992C6D2C1AC582581B63E66BB8C1DC556C426040BF4FA17C9029D351C`.

No aparelho `SM-S926B`, firmware `S926BXXSHDZH3`, serial ADB `RQCWC05E23D`:

| chamada | entrada | configuração | resultado | estado |
| --- | --- | --- | --- | --- |
| prepare | `13579BDF` | `submit=false` | nenhum CS; recursos preparados e liberados | PASS |
| submit-13579bdf | `13579BDF` | add66, metadata separada | `13579C21`; 1 palavra alterada, 0 guardas | PASS |
| submit-2468ace0 | `2468ACE0` | add66, metadata separada | `2468AD22`; 1 palavra alterada, 0 guardas | PASS |
| no-dispatch | `13579BDF` | dispatch substituído por NOP | `CAFEDEAD`; 0 palavras alteradas | PASS |
| relocated | `0BADCAFE` | output `0x400180000`, programa `0x100240000`, descritor `0x100150000` | `0BADCB40`; 1 palavra, 0 guardas | PASS |
| SPIR-V compacto | `01020304` | `compact66.spv` → IR → emissor → API | `01020346`; 1 palavra, 0 guardas | PASS |

Para os submits positivos e o controle: `CS_SUBMIT raw=0 errno=0`, `WAIT_CS
raw=0 errno=0`, `seqno=1`, `fence_completed=1`, `readback_valid=1`,
`fd_closed=1`, `retirement_deferred=0`, contexto antes/depois sem hangs/reset,
`fault_count=0`. O controle teve fence válida, mas `memory_effect_verified=0`
por definição; sua verificação independente foi `no_dispatch_control=PASS`.

## Chamadas repetidas no mesmo processo

`tools/sgpu-submit-client.c` em um único processo reutilizou o mesmo array de
programa emitido por C e fez quatro chamadas consecutivas: `prepare`, `submit_a`,
`submit_b` e `control`. Cada submit recebeu novamente handles `1,2,3,4`, contexto
`1` e lista `1` (o kernel liberou o estado anterior ao fechar o fd). Os quatro
retornos do cliente foram zero; os dois submits positivos tiveram readback
correto e o controle preservou todos os sentinelas. O log completo é
`logs/same-process-client.log`.

## ABI registrado por chamada

Cada BO tem 64 KiB, domínio GTT, alinhamento 4096; IB em `0x08000000`, RWX,
1024 bytes/256 DWORDs; output RW; programa RWX; descritor RW. A consulta no
aparelho retornou device `0x73a0`, chip revision `0x02600200`, family 147,
COMPUTE IP 1/ring 1, rings `0x7`, alinhamentos IB start/size 32/32. BO list tem
quatro entradas de 8 bytes. O chunk é `AMDGPU_CHUNK_ID_IB`, `length_dw=8`, com
ponteiros `uint64_t`; flags CS zero. O prazo de `WAIT_CS` é absoluto, monotônico,
2 s. Não há syncobj: a fence é o seqno de CS observado por `WAIT_CS`.

## Falhas e limites preservados

- `dmesg` continua negado ao shell (`Operation not permitted`), preservado em
  `logs/dmesg-*.log`; os snapshots de `logcat -b kernel` desta bateria estão
  vazios e também foram preservados.
- `ioctl==0` não foi usado como prova: todos os sucessos exigem fence e efeito
  observável (ou o controle negativo sem efeito).
- A API ainda é deliberadamente restrita: VAs/endereço, metadata, estado de
  dispatch, formato de descritor e constantes aceitas são os valores já
  verificados. Não é ABI AMD genérico, não é NIR/ACO, não aceita shaders
  arbitrários e não demonstra rendering/WSI.
- A extração não prova que metadata separada seja consumida de modo geral; prova
  apenas que o caso testado continua executando após a separação.

## Artefatos e reprodução

Todos os novos arquivos estão em `data/devices/SM-S926B/2026-09-07-submit-api-01/`;
`EXPERIMENT.json` contém comandos, fingerprint, hashes e SHA-256 de cada log.
Os binários de build e suas fontes/header estão em
`radv-xclipse940/build-shader-submit-20260907-01/` e
`radv-xclipse940/build-submit-client-20260907-01/`. Os diretórios remotos novos
foram `/data/local/tmp/radv-submit-api-20260907-01/` e
`/data/local/tmp/radv-submit-client-20260907-01/`; nenhum artefato anterior foi
apagado ou sobrescrito.

O auditor `radv-xclipse940/tests/test_submit_api_evidence.py` cobre este
relatório e o contrato sem ambiente/process-exit; a bateria direcionada totaliza
73 testes e terminou `OK`.

## Onde o port para agora

O caminho mínimo reutilizável chega a execução compute verificável no S926B:
SPIR-V restrito → IR → emissor C → API de recursos/submit → fence → readback.
O próximo bloqueio técnico é substituir o contrato fixo por objetos de pipeline,
descritor e recursos com validação incremental, e depois mapear uma expansão
segura da IR. A compatibilidade ISA/ABI geral, compilador independente, cold boot,
rendering, WSI e integração RADV/Eden continuam não demonstrados.
