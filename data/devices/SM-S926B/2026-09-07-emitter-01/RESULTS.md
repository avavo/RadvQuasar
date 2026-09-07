# Emissor C integrado: execução sem arquivos de captura — 2026-09-07

## Avanço de implementação

Novo módulo `src/sgpu_program.c`, API pública `include/sgpu_program.h`, integrado
ao build do probe e à biblioteca xclipse_common do Meson. O executável Android
agora gera programa/metadata/descritor em memória e executa pelo caminho próprio
de BO→VA_MAP→BO_LIST→IB→CS→fence→readback. Nenhum BO capturado é necessário em
runtime neste modo. Apenas o executável foi enviado ao diretório remoto novo.

API `sgpu_program_emit_add(destination, bytes, constant)` emite o kernel conhecido
`output[16] = push_u32 + constant`, para constantes1/2/64/65/66. Retorna0 ou
errno negativo e não altera o destino se os argumentos forem inválidos.
Gera64KiB a partir de prefixo/sufixo, campo de operando, padding e metadata
observados nas capturas anteriores. Não lê arquivo, não usa Python ou Vulkan.

As instruções conhecidas ainda têm origem Samsung. Este é um emissor C de kernel
restrito com upload/execução próprios, não um compilador SPIR-V/NIR geral nem
RADV funcional. A inclusão no Meson foi feita; a compilação executada nesta
sessão foi pelo script NDK, com -Wall/-Wextra/-Werror e análise estática.

## Verificação no Android / hardware

Cinco preparações geraram arquivos de saída antes da relocação (emitted1/2/64/
65/66.bin). Os bytes completos de cada64KiB coincidem com as capturas respectivas.
Esses dumps são saídas para auditoria, nunca entradas do submit.

| Log | Entrada | Operação / readback | Resultado |
| --- | --- | --- | --- |
| submit65 | 13579BDF | +65 → 13579C20 | fence e memória PASS |
| submit1 | 13579BDF | +1 → 13579BE0 | fence e memória PASS |
| submit66 | 2468ACE0 | +66 → 2468AD22 | fence e memória PASS |
| wrap66 | FFFFFFBE | +66 → 00000000 | fence e memória PASS |
| no-dispatch | 2468ACE0 | CAFEDEAD | fence, zero mudanças |
| unsupported-zero | 13579BDF | emitter_rc=-22 | rejeição esperada, CS não chamado |

Em todos os testes SGPU_SHADER_BO e SGPU_DESCRIPTOR_BO apontam para
`/does-not-exist`. Logs mostram program_source=emitted, capture_file_opened=0,
descriptor_source=constructed_16_bytes. Não existe registro reference=SGPU_*.
ELF NEEDED: libc.so e libdl.so, sem libvulkan/libdrm.

Quatro positivos independentes: exatamente uma palavra alterada,16383 guardas
intactas, CS/WAIT_CS raw0 errno0 e wait status0; hangs/reset/state2_flags/
fault_count zero antes/depois. A falha -22 esperada foi preservada com exit1,
cleanup e ausência de CS. Não houve fault/reset reportado pelo contexto.

## Parâmetros completos

Context1 por processo; BO list1, handles1/2/3/4 prioridade0. BOs65536 bytes,
alinhamento4096: IB h1 VA0x08000000 RWX; saída h2 VA0x300080000 RW,
alvo0x300080040; programa h3 VA0x100240000 RWX; descritor h4 VA0x100050000 RW.
Metadata construída inicialmente na convenção de referência e relocada para
0x100050140; bloco original do programa zerado. Nenhuma mudança de instrução
durante essas relocacões já comprovadas.

IB1024 bytes/256 DWORDs; alinhamentos32/32, COMPUTE IP1 instance0 ring1,
rings0x7. CS flags0, um chunk IB id1 length_dw8 flags0; pointers uint64.
Syncobj nenhum; seqno1/WAIT_CS, timeout absoluto monotônico2s e externo15s.
CACHESYNC GPU antes/CPU após fence. Logs registram todos os DWORDs, chunks,
endereços CPU/VA, handles, raw returns/errno, estado e teardown.

Dmesg antes/depois negado(exit1); logcat kernel vazio e filtrado preservado.
Sem diagnóstico global completo, root/reboot ou limpeza de evidências.

## Reprodução e limites

Build novo: `scripts/build-shader.ps1 -OutputDirectory <diretório-novo>`.
Enviar apenas o executável resultante a um diretório remoto novo. Exemplo
de comando já validado, depois de conceder permissão de execução ao binário:

```sh
SGPU_EMIT_PROGRAM=1 SGPU_SYNTH_DESCRIPTOR=1 \
SGPU_EXPECT_ADD_CONSTANT=66 SGPU_PROGRAM_VA=0x100240000 \
SGPU_METADATA_MODE=split-zero-original \
SGPU_SHADER_BO=/does-not-exist SGPU_DESCRIPTOR_BO=/does-not-exist \
timeout 15 /data/local/tmp/radv-emitter-20260907-01/sgpu-shader-probe --submit 0x2468ace0
```

AddOne/AddTwo continuam compatíveis; AddConstant seleciona64/65/66. A seleção
de modo é explícita por SGPU_EMIT_PROGRAM=1. O caminho anterior que lê capturas
continua disponível. Opcional SGPU_PROGRAM_DUMP grava o programa antes de fixups,
em arquivo exclusivo: falhas de open/write/close e errno são registradas.

O emissor não aceita outros índices/operações/constantes, não faz alocação de
registradores, e os endereços do probe continuam limitados às opções testadas.
Ainda depende de máquina já inicializada pelo sistema; cold boot não demonstrado.

## Artefatos / parada

Build `radv-xclipse940/build-shader-emitter-20260907-01`, snapshots do probe,
IB, sgpu_program.c/h e manifest. SHA256 executável:
E61881DDEF3E375A8FE9123663FCA5435F85966984D7D129F46C5122F083AC9C.
Remoto `/data/local/tmp/radv-emitter-20260907-01`. identity.log confirma hash
e firmware S926BXXSHDZH3. JSONs adjacentes a logs preservam comandos/horários/
exitCode/SHA256; dumps emitted*.bin preservam o resultado real do emissor C.
Quatro auditorias novas: emissão Android igual ao compilador, efeito sem arquivos,
rejeição/controle e proveniência. Total59 testes direcionados passaram.

Refutada: necessidade de fornecer um arquivo BO capturado para executar esse
kernel. Limite principal agora: o emissor recebe somente uma constante para uma
operação fixa. Próximo trabalho de integração: definir uma representação restrita
de shader (push uint32, soma constante, store SSBO) e traduzi-la para esta API,
validando tipos/recursos e rejeitando shaders fora do subconjunto. Isso permite
avançar para entrada SPIR-V com fronteiras claras. RADV/WSI ainda pendentes.
