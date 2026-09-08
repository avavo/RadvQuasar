# Shader com cópias locais -> NIR -> GPU

Confirmado no S926B em 2026-09-08: o SPIR-V de
`uint v = parameters.value; uint w = v; output_data.words[16] = w + 1u;`
foi traduzido pelo Mesa/NIR e executado com fence/readback correto.
O parser legado rejeitou esse mesmo input (`primary_legacy_rc=-95`).
Uma referência SPIR-V distinta, com expressão direta `push + 1`, foi aceita
pelo legado e produziu IR/programa exatamente iguais antes de qualquer submit.
Não há fallback do shader com cópias para o parser antigo.

## Mudança pequena

Somente o cliente e o runner foram estendidos: `--compare-reference ref.spv`
(offline) e `--submit-reference ref.spv` (Android) comparam o NIR do input
principal com o IR/emitter do SPIR-V de referência. Igualdade de IR e dos
65536 bytes é obrigatória antes de abrir GPU. Referência errada (+2) foi
rejeitada offline, exit 1; referência correta passou, exit 0. Não se recebem
programas nativos externos. Parser, frontend NIR, lowering, encoder, IB e
submit API não foram alterados neste avanço.

Isto comprova normalização de cópias pelo Mesa, NÃO um novo opcode mov na ISA.
O emitter continua com forma fixa derivada das observações anteriores. Não
houve nova hipótese/encoding de ISA ou ABI SGPU.

## Resultados

Oito submits: NIR com cópias e legado direto, cada um com quatro casos:
`13579bdf -> 13579be0`, `2468ace0 -> 2468ace1`, wrap `ffffffff -> 0`,
controle sem dispatch `cafedead`. CS/WAIT raw=0 errno=0 e fence=1 em todos;
seis positivos mudaram uma palavra, dois controles nenhuma, guards intactos.
Contextos antes/depois: hangs/reset/flags/fault_count=0. Logcat pós-teste sem
matches de falhas GPU; dmesg negado, exit 1 preservado. Não provar ausência
global de faults com um log kernel inacessível.

Mesmos recursos do milestone anterior: BOs 64KiB handles1/2/3/4, VAs
IB 08000000 / output 300080000 / shader 100240000 / descriptor 100050000;
BO list1, context1 por fd novo; IB1024, alinhamento32, IP1 instance0 ring1;
chunk IB1 length_dw8; fence seqno1/WAIT_CS deadline2s, timeout externo40s.
Os valores efetivos, endereços dos chunks, DWORDs IB, errno, consultas e
teardown estão integralmente em `run.log`; comando/UTC/hash/exit em `run.json`.

Binário Android `radv-xclipse940/build-nir-android-copy-20260908-01/sgpu-nir-client`,
SHA256 `5121B5387E9D776D334A171D132AF9F36F7A4FB0DECF8717DCDD30F1074E34B7`.
Host `build-nir-host-copy-20260908-01`, SHA256
`B2FDDD1767C657B2AB928D6B872205117C9E30B5F33919AE348C29F12C20EA18`.
Ambos compilados com -Wall -Wextra -Werror; manifests/snapshots ao lado.
23 checks host antigos passaram novamente; logs em `../2026-09-08-nir-copy-host-01`.

## Reprodução

Na raiz `C:\Users\alvaro\Documents\radv`, usando diretórios novos:

```powershell
./radv-xclipse940/scripts/build-nir-client.ps1 -MesaBuild radv-xclipse940/deps-nir-20260907/build-android-repro -OutputDirectory radv-xclipse940/build-nir-copy-next
./radv-xclipse940/scripts/test-nir-device.ps1 -Serial RQCWC05E23D -Binary radv-xclipse940/build-nir-copy-next/sgpu-nir-client -Spirv data/devices/SM-S926B/2026-09-07-nir-01/host-tests-02/copy.spv -ReferenceSpirv data/devices/SM-S926B/2026-09-07-nir-01/host-tests-02/add-1.spv -ReportDirectory data/devices/SM-S926B/nir-copy-next -RemoteDirectory /data/local/tmp/radv_nir_copy_next
```

O runner registra hashes de ambos os SPIR-V. Sem referência explícita, o
comportamento anterior é preservado. `--nir-only` continua sem submit.

## Ponto de parada

Forma adicional de código-fonte validada via NIR sem ampliar ISA/emitter.
Próximo bloqueio permanece leitura de SSBO e composição de operações além
da forma nativa fixa: investigar uma operação e seu encoding por vez nas
evidências existentes, antes de qualquer novo submit especulativo.
