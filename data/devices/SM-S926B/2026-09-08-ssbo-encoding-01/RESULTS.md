# Encoding SSBO próprio -> SGPU -> fence/readback

## Resultado

Confirmado no S926B/Xclipse940: `sgpu_program_emit_ssbo_add()` gera em C um
programa para `buffer[16] = buffer[0] + {1,2}`; `sgpu_submit_run()` o executa
sem abrir qualquer captura/programa nativo Samsung. Oito submits passaram:
duas entradas, wrap e controle sem dispatch para cada constante.

| Constante | Input13579bdf | Input2468ace0 | Inputffffffff | Sem dispatch |
| --- | --- | --- | --- | --- |
| 1 | 13579be0 | 2468ace1 | 00000000 | cafedead |
| 2 | 13579be1 | 2468ace2 | 00000001 | cafedead |

CS/WAIT raw=0 errno=0, fence=1, input[0] preservado e guards intactos.
Positivos alteram uma palavra; controles nenhuma. A contagem agora compara
contra o baseline real (input semeado em[0], sentinela nos demais índices),
não conta a escrita inicial da CPU como efeito GPU.

O caminho push foi recompilado com a API alterada e passou no S926B:
prepare sem CS, duas entradas, no-dispatch e descriptor fornecido pelo caller.
`push-regression.log` termina em `client_pair=PASS`.

## Encoding e proveniência

`src/sgpu_program.c` adiciona função separada, sem mudar o encoder push.
Só aceita 1 e2; rejeita demais constantes, ponteiro nulo e tamanho insuficiente
sem modificar o destino. Padding/metadata também são gerados em C.

Os dois arquivos `generated-1.bin` e `generated-2.bin`, emitidos no host,
foram comparados integralmente (65536 bytes) às capturas de referência:

- +1: 36D09DFB2F5880479043246EDB8C1EF4D54D402862DDD3241F9795D3581D370F.
- +2: A1ABAB8BD7954D6990628CA7367659F3BEF645BD61CA1A34BE6F9FFE91AD8EB1.

O campo em+0x28 é selecionado explicitamente como4a000081/4a000082.
Não há extrapolação para outros literais/opcodes. Os demais DWORDs são
preservados como sequências opacas com proveniência nas duas capturas.
É código gerado sem arquivos nativos de entrada, mas encoding DERIVADO de
capturas, não descoberta independente/completa da ISA. Não copiamos stream
PM4 inteiro, PAL ou encoding Adreno.

## Convenção de recursos

Campo opt-in `sgpu_submit_request.ssbo_read` (zero mantém o comportamento
push anterior); recompile consumidores da API experimental após a mudança.
Antes de abrir GPU, o modo SSBO exige output16, descriptor construído,
metadata não separada e programa exatamente igual à emissão admitida +1/+2.

No IB construído pelo backend: SH[2e13]=6, descriptor em SH[2e42]; não escreve
push em SH[2e42]. No modo antigo permanecem SH[2e13]=8, descriptor em SH[2e43]
e push em SH[2e42]. Agora esse conjunto de estado também foi confirmado no
submit independente, não apenas observado no stream Samsung.

BOs de64KiB; handles1/2/3/4 para IB/output/program/descriptor, BO list1 e
context1 em cada fd novo. VAs: IB08000000, output300080000,
program100240000, descriptor100050000. Input em output+0, destino em+0x40.
IB1024 bytes, HW_IP alignment32/32, IP compute1 instance0 ring1;
chunk IB id1 length_dw8, CS flags0. Fence seqno1/WAIT_CS deadline2s,
timeout externo10s. Descriptor16bytes igual ao observado na referência.
Nenhum novo ioctl/ABI kernel foi inventado; mudança é na API userspace e
convenção de argumentos deste shader.

Todos os logs dos submits registram chunks/pointers, contexto, BOs/VA/list,
DWORDs IB, seqno, timeout absoluto, raw returns/errno, cache sync, memória,
consultas e teardown. Antes/depois: hangs/reset/flags/fault_count=0.
Busca por falhas GPU no logcat pós-suite: zero matches. dmesg negado (exit1);
não afirmar ausência global de faults com log kernel inacessível.

## Artefatos e reprodução

Android: `radv-xclipse940/build-ssbo-android-20260908-01/sgpu-ssbo-client`,
SHA256 7D6CEE5FD1635534745C7567B4796D83CC550EBBB774347AA55EA126EF30C1E4.
Regressão: `build-push-regression-20260908-01/sgpu-submit-client`,
SHA256 58D5F1202893563651A1832F0FCBB239A5F5736158F0773C6FB2AC4D94D97213.
Manifests, flags e snapshots ao lado; NDK27/API34, -Wall -Wextra -Werror e
clang static analysis passaram. Host usa Zig0.13.0 cc com os mesmos warnings.

```powershell
# C:\Users\alvaro\Documents\radv; sempre diretório novo
./radv-xclipse940/scripts/build-submit-client.ps1 -SsboEncoding -OutputDirectory radv-xclipse940/build-ssbo-next
# Instale esse binário em diretório remoto novo e chmod755.
# CLI: sgpu-ssbo-client --run <1|2> <case>
# case0:13579bdf, case1:2468ace0, case2:ffffffff, case3:no-dispatch.
# Comece por --run 1 3, depois --run 1 0; pare na primeira falha.
# Comandos usados com timeout e todos os exit codes: arquivos .json desta pasta.
```

`--emit <1|2> <arquivo-novo>` é offline, usa abertura exclusiva `wbx`.
O modo `--run` não carrega esse arquivo: chama o encoder novamente na memória.
Remoto `/data/local/tmp/radv_ssbo_encode_20260908_01` foi preservado.
Primeiro controle `control1`, depois `add1-case0`, `add1-case1/2`,
`add2-case3/0/1/2`; nenhum submit falhou ou foi repetido para ocultar erro.

111 auditorias passam (107 anteriores +4), `evidence-tests.log`.
Unidade C `tests/test_ssbo_program.c`: sete rejeições sem alteração,
duas emissões aceitas e guard depois da área de escrita, `encoder-unit.log`.
`git diff --check` passou. Nenhuma evidência anterior foi sobrescrita.

## Ponto de parada

Encoding restrito + estado SGPU + leitura SSBO agora comprovados no backend
próprio. NIR ainda rejeita load SSBO e não chama esse encoder. Próximo passo:
representar explicitamente origem push versus SSBO[0] na IR e conectar o
lowering NIR ao novo emitter, mantendo rejeição de endereços/índices dinâmicos
e comparação com estas evidências. Não expandir já para memória genérica.
