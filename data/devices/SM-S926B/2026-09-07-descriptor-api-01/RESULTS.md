# Descritor fornecido pelo chamador — 2026-09-07

## Hipótese testada

Depois da API `sgpu_submit_run()` passar com o descritor sintético interno, o
menor passo seguinte era exercitar a entrada de recurso real: um cliente fornece
um array de 64 KiB com os quatro DWORDs observados (`0x80000, 3, 65536,
0x30014fac`). Este teste mantém programa, IB e VAs já verificadas; usa
`split_metadata=false` para isolar apenas a origem do descritor.

## Resultado no S926B

O cliente `build-submit-client-20260907-02` (SHA-256
`C40E6A5C169DEF5BCED19C8B5CE778EAADEFE5451FA853B5C2D8B161F8E2631E`) executou
em um único processo: preparação, dois submits com descritor sintético, controle
sem dispatch e, por fim, `caller_descriptor` com o array fornecido pelo cliente.
Todas as chamadas retornaram `rc=0`, `fd_closed=1`, contexto/BO list/handles
novamente `1`/`1`/`1,2,3,4`.

Na chamada nova:

- `CS_SUBMIT raw=0 errno=0`, `WAIT_CS raw=0 errno=0`, `seqno=1`;
- fence concluída e CACHESYNC para CPU;
- entrada `0x11223344`, readback `0x11223386` (`+66`);
- `changed_words=1`, `bad_guards=0`, `memory_effect_verified=1`;
- estado do contexto sem hangs/reset e `fault_count=0` antes/depois.

O log completo está em [client.log](logs/client.log). Dmesg negado e logcat
kernel preservados em `logs/dmesg-*.log` e `logs/logcat-kernel-after.log`.

## Interpretação e limites

Confirmado: o backend não precisa construir o descritor dentro da função quando
recebe um descritor válido por memória do chamador; o mesmo ciclo BO/VA/BO-list/
IB/fence/readback continua observável. Refutado neste caso: a hipótese de que o
descritor sintético interno era obrigatório.

Isso não generaliza o layout: a API ainda exige os quatro DWORDs e VAs/metadata
do template Samsung. Não foi testado binding diferente, stride diferente,
array de descritores, pipeline Vulkan, NIR/ACO ou ISA AMD. A separação de
metadata não foi combinada nesta chamada de propósito, para preservar uma
hipótese por experimento.

## Próximo bloqueio

O próximo passo é representar descritor e recursos como objetos validados (em
vez de VAs e DWORDs fixos), começando por variações de tamanho/offset obtidas de
capturas controladas. Cada variação deve manter fence e readback e ser isolada
de alterações no programa/IB.
