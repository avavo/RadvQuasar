# Relocação limitada do programa — SM-S926B — 2026-09-07

## Resultado confirmado no hardware

Programa movido de `0x100040000` para `0x100240000`, sem mapear a VA antiga
nesse contexto. Dois submits com valores distintos concluíram WAIT_CS e
escreveram exatamente a palavra 16 da saída, preservando as 16383 guardas.
Nenhuma instrução foi modificada. Um baseline no endereço original também
passou. Controle sem dispatch concluiu fence sem modificar memória.

| Log | Experimento | Fence | Readback / efeito |
| --- | --- | --- | --- |
| program-prepare.log | VA nova, sem CS | não solicitado | saída intacta antes do CS |
| baseline-submit.log | VA original | status 0 | 13579BDF, 1 palavra |
| program-submit.log | VA nova | status 0 | 13579BDF, 1 palavra |
| program-repeat.log | VA nova, outro valor | status 0 | 2468ACE0, 1 palavra |
| program-no-dispatch.log | VA nova, sem DISPATCH_DIRECT | status 0 | CAFEDEAD, 0 palavras |

Todos os submits: CS raw=0 errno=0, seqno=1; WAIT_CS raw=0 errno=0;
hangs/reset/state2_flags/fault_count zero antes e depois. Isso é observação
UAPI do contexto, não garantia de ausência de eventos globais.

## Hipótese e alteração única

O último estágio comprovado era saída/descritor relocáveis e descritor
construído, mas programa ainda fixo. O bloqueio imediato era identificar os
campos associados à VA do programa e testar sua relocação conjunta.

O dump tem DWORDs não-zero no prefixo 0x000–0x128 e no bloco 0x140–0x14f;
0x150 até o fim do BO é zero. Não se afirma que todo o prefixo seja instrução
ativa. O bloco em +0x140 contém `00040140 00100001 00000000 0003DFAC`.
Seu primeiro DWORD coincide com os 32 bits baixos da própria VA.

Alterações da relocação, como uma única hipótese de endereçamento:

| Campo | Antes | Depois |
| --- | --- | --- |
| VA do BO programa | 100040000 | 100240000 |
| SET_SH_REG 0x20c / PGM_LO | 01000400 | 01002400 |
| SET_SH_REG 0x241 / USER_DATA1 | 00040140 | 00240140 |
| DWORD do BO em +0x140 | 00040140 | 00240140 |

O probe compara todos os DWORDs com uma cópia anterior ao patch, permite
mudança somente em +0x140 e registra antes/depois. O auditor compara os IBs
baseline/relocado: somente PGM_LO e USER_DATA1 diferem. PGM_HI, USER_DATA0,
metadata restante, recursos, descritor de saída e instruções são preservados.

Refutada para este shader/contexto: a exigência de manter o BO programa na VA
original. Não foi provada a necessidade individual de USER_DATA1 ou do patch
+0x140; podem ser redundantes para esse shader. A interpretação de +0x140 como
descritor autorreferente permanece hipótese, e não ABI geral comprovada.
Nenhuma conclusão de compatibilidade ISA AMD/GFX10 decorre deste resultado.

## Parâmetros de cada submit

Context=1 novo por processo; BO list=1, quatro entradas de prioridade 0:

- handle 1: IB `0x08000000`, RWX;
- handle 2: saída `0x300080000`, RW; alvo `0x300080040`;
- handle 3: programa `0x100240000` (baseline `0x100040000`), RWX;
- handle 4: descritor construído `0x100050000`, RW.

BOs 65536 bytes, alinhamento de alocação/VA 4096. IB 1024 bytes/256 DWORDs;
HW_IP_INFO exige alinhamento início/tamanho 32/32. COMPUTE IP=1 instance=0
ring=1, rings disponíveis=0x7. CS flags=0, um chunk IB id=1 length_dw=8,
IB flags=0. Array de ponteiros de chunks uint64; endereços CPU efetivos no log.
Syncobj=nenhum; fence=CS seqno/WAIT_CS. Prazo absoluto monotônico de 2 segundos;
timeout externo de 15 segundos. CACHESYNC GPU antes, CPU após fence.
Todos os 256 DWORDs do IB, retornos/errno, estados e teardown estão nos logs.

## Proveniência e observabilidade

Build com -Wall -Wextra -Werror e análise estática sem diagnóstico:
`radv-xclipse940/build-shader-program-20260907-01`, snapshots C/header e manifest.
SHA256 do executável local e remoto:
`0E785208DA6F5D2F48B5734D7BF0D1C03E24D6D86009DFA642E63013BDDF728A`.
Remoto: `/data/local/tmp/radv-program-20260907-01/sgpu-shader-probe`.
Programa original: capture-03 do experimento shader-01, SHA256
`8D8B8AF7C575A21887D9B3D84131C1375560C9EA566165515EE4C42269C409F4`.
Somente a cópia no BO novo é patchada; arquivo original intacto.

`identity-before.log` registra fingerprint S926BXXSHDZH3/kernel e hashes.
Cada JSON adjacente preserva comando completo, horário, exitCode e hash do log.
`dmesg-before/after` preservam Permission denied, exit 1. Logcat kernel vazio;
logcat filtrado registra comandos ADB/io_stats, não diagnóstico GPU útil.
Não houve reboot, limpeza de logs ou alteração de permissões do sistema.

`test_program_evidence.py` adiciona cinco auditorias de logs, hashes,
completion/efeito/contexto, diferenças de IB e controle negativo. Os quatro
auditores direcionados passaram: 22 testes. Não são execução GPU no host.

## Ponto exato de parada e próximo bloqueio

Programa capturado executa em duas VAs na mesma região alta 1. O pipeline
BO → VA_MAP → BO_LIST → IB → CS → fence → readback continua comprovado.
Ainda dependemos dos bytes compilados pelo ICD Samsung; não é RADV funcional.

Próximo experimento pequeno: separar o bloco +0x140 do BO de programa e testar
se USER_DATA1 precisa dele, mantendo instruções e demais parâmetros constantes.
Antes de remover/desmapear metadata, determinar pelo source/capturas o alcance
dos acessos; não provocar faults arbitrariamente. Depois, variar um único
índice do GLSL e comparar capturas para correlacionar a ISA sem presumir AMD.
Relocação entre regiões altas, ABI geral de recursos, compilador independente,
cold boot, integração RADV e rendering/WSI permanecem não demonstrados.
