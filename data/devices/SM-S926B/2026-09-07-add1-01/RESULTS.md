# Aritmética uint32: value + 1u — 2026-09-07

## Confirmado no hardware

Shader compilado/capturado pela Samsung executou soma de 1 por submit próprio,
com entrada diferente do resultado observado. Índice16 e recursos preservados.

| Log | Entrada GPU | Readback | Resultado |
| --- | --- | --- | --- |
| vendor-add1 | 13579BDF | 13579BE0 | Vulkan Samsung, fence, mismatches0 |
| baseline | 13579BDF | 13579BDF | programa anterior, fence, guardas intactas |
| add1 | 13579BDF | 13579BE0 | submit próprio, fence, guardas intactas |
| repeat | 2468ACE0 | 2468ACE1 | submit próprio, fence, guardas intactas |
| wrap | FFFFFFFF | 00000000 | submit próprio, fence, guardas intactas |
| no-dispatch | 2468ACE0 | CAFEDEAD | fence, nenhuma palavra alterada |

Prepare separado passou sem CS. Cada positivo independente modificou exatamente
uma palavra; 16383 guardas intactas. Os três casos confirmam a soma incluindo
wrap uint32. O baseline e add1 têm IBs integralmente idênticos para mesma entrada.
O valor esperado não é escrito no IB: USER_DATA2 contém a entrada original.
Não há WRITE_DATA no IB independente. Não se confunde cálculo esperado CPU com
efeito GPU: saída começa sentinel e o controle sem dispatch permanece sentinel.

## Hipótese isolada / mudanças

Último estágio: três índices confirmavam deslocamento de escrita. Faltava
correlacionar uma operação sobre dados. GLSL ganhou variante ADD_ONE, default
desativada, índice16: `parameters.value + 1u`. SPIR-V validado, OpIAdd presente.
As aplicações ganharam `SGPU_EXPECT_ADD_ONE=1` somente para calcular/registrar
o resultado esperado; valor push constant continua sendo o argumento original.
Valores cujo resultado coincide com sentinel são rejeitados antes do submit.

Não se editou código nativo: o programa submetido veio da captura vendor.
No BO64KiB, 12 DWORDs diferem do baseline: +0x0c até +0x30, mais +0x12c/+0x130.
Metadata e bytes de +0x140 até o fim permanecem idênticos. Alterações exatas:

| Offset | Baseline | Add1 |
| --- | --- | --- |
| 0c | BE800003 | 80008102 |
| 10 | 7E000202 | BE820003 |
| 14 | F4080000 | BE830001 |
| 18 | F8000000 | F4080101 |
| 1c | BF89FC07 | F8000000 |
| 20 | E0684040 | 7E000200 |
| 24 | 80000000 | BF89FC07 |
| 28 | BFB00000 | E0684040 |
| 2c | BF9F0000 | 80010000 |
| 30 | BF9F0000 | BFB00000 |
| 12c | 00000000 | BF9F0000 |
| 130 | 00000000 | BF9F0000 |

O estado de registradores do dispatch capturado permaneceu compatível com o
construtor atual, verificado pelo decoder antes do submit. Mudanças de alocação
de registradores/ordenação do programa são hipótese; nenhum DWORD é declarado
opcode de soma apenas por semelhança AMD. `80008102` em +0x0c é candidato para
comparação futura, não identificação comprovada da ISA.
Refutada neste caso: necessidade de modificar IB/recursos para essa soma simples.

## ABI / submit / falhas

Context1 por processo, BO list1, handles1/2/3/4 prioridade0; BOs65536/alinhamento4096:
IB h1 0x08000000 RWX; saída h2 0x300080000 RW (alvo0x300080040);
programa h3 0x100240000 RWX; descritor h4 0x100050000 RW.
Metadata em0x100050140, bloco original zerado, demais bytes do programa preservados.
IB1024 bytes/256 DWORDs; IP COMPUTE1 instance0 ring1, rings0x7, alinhamento32/32.
CS flags0, um chunk IB id1 length_dw8 flags0, pointers uint64. Syncobj nenhum;
CS seqno1/WAIT_CS, prazo absoluto monotônico2s, timeout externo15s.

Todos os submits independentes: CS/WAIT_CS raw0 errno0, wait status0;
hangs/reset/state2_flags/fault_count zero antes/depois. CACHESYNC GPU antes,
CPU após fence. Logs completos preservam contexto, handles/VAs, BO list,
todos os DWORDs do IB, chunks/ponteiros, retornos/errno, timeout e teardown.
Não houve falha de submit nesta série. Dmesg negado antes/depois (exit1);
logcat kernel vazio, filtrado preservado. Não é observabilidade kernel global.

A captura Vulkan usa o hook existente e fence2s/timeout20s; registra chunks,
VAs/BOs e raw ioctls, mas não adiciona consultas de contexto/fault vendor. O
protocolo completo acima pertence ao probe independente, não à captura Vulkan.

## Artefatos / verificação

Diretório remoto novo `/data/local/tmp/radv-add1-20260907-01`; capture-add1 com
14 snapshots,1576960 bytes. Builds com snapshots/manifests:
`radv-xclipse940/build-reference-add1-20260907-01` (AddOne=true, OutputIndex16,
SPIR-V/assembly/fontes) e `build-shader-add1-20260907-01` (análise estática limpa).

SHA256 programa: `D3C524CFEE0E5132305A92161005B1B5A36896157646BCC3CC36193FABBDD052`.
SHA256 probe: `C186EB61D6099C67DD1326388508F97C9567421F52D6880C8761EBB8FA9E705F`.
identity.log confirma hashes/firmware S926BXXSHDZH3. JSONs adjacentes preservam
comandos, timestamps, exitCode e hashes. Nenhum arquivo anterior sobrescrito.
Cinco auditorias novas, incluindo entrada real no IB e resultado diferente na
memória, mudanças nativas e wrap. Total41 testes direcionados passaram.

## Ponto de parada / próximo bloqueio

Operação aritmética observável comprovada, ainda com programa Samsung capturado.
Próxima hipótese pequena: capturar `value + 2u` e comparar com add1, mantendo
índice/recursos iguais. Isso pode distinguir campo de constante das demais
mudanças de código; só testar após conferir o estado do dispatch e os bytes.
Não implementar emissor/ACO a partir de um único candidato de instrução.
ISA/ABI geral, uso de USER_DATA1, cold boot, compilador independente, RADV e WSI
permanecem abertos.
