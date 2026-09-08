# NIR -> leitura SSBO -> encoder -> GPU

## Resultado confirmado

No SM-S926B, firmware S926BXXSHDZH3, o caminho completo passou:
SPIR-V -> Mesa24.3.4 spirv_to_nir -> NIR -> lowering Xclipse -> IR com origem
SSBO -> emitter C -> sgpu_submit_run -> CS/WAIT/fence -> readback correto.
Sem carregar programa nativo/captura Samsung. Não é compilação ISA genérica.

Foram executados quatro conjuntos, cada um com oito casos (NIR e referência,
duas entradas, wrap e controle sem dispatch):

| Pasta | Shader NIR | Referência | Entrada13579bdf | Entrada2468ace0 | Wrapffffffff |
| --- | --- | --- | --- | --- | --- |
| nir-ssbo-gpu-01 | SSBO[0]+1 | push+1 | 13579be0 | 2468ace1 | 00000000 |
| nir-ssbo-gpu-02 | SSBO[0]+2 | push+2 | 13579be1 | 2468ace2 | 00000001 |
| nir-ssbo-gpu-03 | cópias de SSBO[0], +1 | push+1 | 13579be0 | 2468ace1 | 00000000 |
| nir-ssbo-gpu-04 | push+66, regressão | push+66 | 13579c21 | 2468ad22 | 00000041 |

32 submits passaram. CS/WAIT raw=0 errno=0, fence=1 em todos. Positivos:
uma palavra alterada; controles: nenhuma, destino cafedead. Guards intactos,
input SSBO[0] preservado. QUERY_STATE/STATE2/FAULTS antes/depois com hangs,
reset, flags e fault_count zerados. Logcat posterior dos quatro conjuntos
sem matches de falhas GPU; dmesg negado, exit1 preservado. Isto limita a
observabilidade e não prova ausência global absoluta de faults.

## Implementação e limites

- `include/sgpu_shader.h`: IR distingue `SGPU_SHADER_INPUT_PUSH=0` de
  `SGPU_SHADER_INPUT_SSBO0=1`. Parser antigo continua produzindo PUSH por
  inicialização zero; consumidores devem ser recompilados após mudança da IR.
- `src/sgpu_nir_lower.c`: valida deref de SSBO set0/binding0, índice0,
  runtime array uint32 stride4/struct offset0. Carrega uma origem simbólica
  SSBO_VALUE e aceita exatamente um iadd +1/+2 e store no índice16.
- `tools/sgpu-nir-client.c`: seleciona emitter e flag ssbo_read pela IR;
  referência push continua selecionando modo antigo. Não troca recursos
  silenciosamente no backend nem reinterpreta qualquer load genérico.
- `tests/run_nir_host.py --ssbo`: habilita expectativa nova e casos dirigidos.
  Os logs históricos em que SSBO era rejeitado foram preservados.

Aceita cópias locais normalizadas pelo Mesa e soma com operandos comutados.
Rejeita índices diferentes de0, índice dinâmico, cargas múltiplas, bindings/sets
distintos, coherent/volatile, SSBO+3/+64 e demais operações sem representação.
Mantidos workgroup1x1x1, entrada única e destino fixo16. Não suporta dois BOs
independentes in/out, offsets arbitrários, atomics ou programa genérico.

O encoder e a API SGPU já validados NÃO foram alterados neste avanço.
SHA256 de `sgpu_program.c` atual e snapshot da sessão de encoding:
B6D9284D9BFE1A9F4BA91CA6493606D1E72D94E34C6383A04F01E669B2986277.
Os opcodes continuam opacos e derivados das capturas documentadas; geração
sem arquivos de captura não equivale a descobrir a ISA independentemente.
Nenhuma hipótese nova de ISA AMD/Adreno foi adicionada.

## Comparação correta com o legado

O legado rejeita SPIR-V de leitura SSBO (-95 no Android; -129 no Windows).
Por isso o teste exige `--submit-reference <push-equivalente.spv>` explícito.
O cliente exige igualdade dos campos semânticos da IR, exceto a origem
SSBO/PUSH, e usa o mesmo valor de teste em cada origem. Os programas nativos
e convenções são diferentes: o log registra `equivalent_ir_and_program=0`,
`semantic_reference=PASS`, `programs_identical=0` e compara resultados GPU.
Não se afirma equivalência byte a byte entre SSBO e push.

Referência incorreta +2 para shaderSSBO+1 foi rejeitada ANTES da GPU no host,
exit1, `semantic-mismatch.log`. Referência correta passou, exit0. Sem referência,
`--nir-only` apenas compila; `--submit` não libera SSBO por fallback.
No teste de regressão push+66, igualdade completa IR/programa continua passando.

## Estado/artefatos

Os logs de cada pasta preservam contexto, BO handles, VA, BO list, IB VA,
tamanho/alinhamento, IP/ring, chunks/pointers, seqno/fence, timeout absoluto,
raw returns/errno, memória, consultas e teardown.
Modo SSBO: input no mesmo BO output em[0], target16; descriptor em SH[2e42],
SH[2e13]=6. Modo push: descriptor em SH[2e43], SH[2e13]=8.
BOs64KiB, handles1/2/3/4, context1/list1 por fd novo;
VAs08000000/300080000/100240000/100050000, IB1024, alignment32/32,
computeIP1 instance0 ring1, chunkIB1 length_dw8, fence seqno1/WAIT_CS2s,
timeout externo40s. Não houve timeout ou submit falho.

Binário Android `radv-xclipse940/build-nir-ssbo-android-20260908-01/sgpu-nir-client`:
EDF85081B8651F545B0810E6B48AF2A85AD91544C9DD957B5DD7C9DDEA1FB0B1.
Host `build-nir-ssbo-host-20260908-01/sgpu-nir-client.exe`:
048F2D70E6507DE14D60E6E73E5D9008553B485232DC661E00D12600DC902A96.
Manifests, sources/headers e compile database ao lado. Builds do código do
projeto com -Wall -Wextra -Werror passaram em Android e Windows.

`../2026-09-08-nir-ssbo-host-01`: 34/34 testes runtime host, fixtures compilados
com glslc e validados com spirv-val, comandos/retornos/stdout/stderr/hashes.
`evidence-tests.log`: 116/116 auditorias, incluindo as111 anteriores.
git diff --check passou. Nenhum programa/evidência anterior foi sobrescrito.

## Reprodução

Na raiz C:\Users\alvaro\Documents\radv; sempre nomes novos:

```powershell
./radv-xclipse940/scripts/build-nir-client.ps1 -MesaBuild radv-xclipse940/deps-nir-20260907/build-android-repro -OutputDirectory radv-xclipse940/build-nir-ssbo-next
./radv-xclipse940/scripts/test-nir-device.ps1 -Serial RQCWC05E23D -Binary radv-xclipse940/build-nir-ssbo-next/sgpu-nir-client -Spirv data/devices/SM-S926B/2026-09-08-nir-ssbo-host-01/ssbo-read.spv -ReferenceSpirv data/devices/SM-S926B/2026-09-08-nir-ssbo-host-01/add-1.spv -ReportDirectory data/devices/SM-S926B/nir-ssbo-next -RemoteDirectory /data/local/tmp/radv_nir_ssbo_next
# +2: ssbo-add2.spv / add-2.spv; cópias: ssbo-copy.spv / add-1.spv.
# Regressão push: add-66.spv / add-66.spv; novos diretórios para cada execução.
```

Comandos ADB efetivamente usados e hashes das duas entradas estão em
`run.json` e `inputs.json` de cada pasta. O runner para na primeira falha.
Fonte Mesa e dependências continuam as mesmas do milestone NIR inicial.

## Encerramento / próximo bloqueio

Conexão NIR -> SSBO restrito concluída com evidência GPU. A fronteira agora é
generalizar endereços/recursos e representação, não mais habilitar o primeiro
load. Próximo experimento pequeno: isolar offset/índice constante de entrada
em referência controlada e determinar onde é representado no código/estado,
antes de ampliar emitter/lowering. Nenhuma ampliação especulativa foi feita.
