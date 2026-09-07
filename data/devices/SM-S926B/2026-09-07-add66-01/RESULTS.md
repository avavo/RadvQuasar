# Literal 65→66 e execução do programa construído — 2026-09-07

## Confirmado

O compilador Samsung gerou +66 com somente um byte diferente de +65:
em +0x10, 41→42. O DWORD anterior continua 8000FF02. Comparação integral
de64KiB: todo o restante é idêntico, incluindo metadata. Estado do dispatch
conferido com o decoder, sem mudança dos recursos usados pelo probe.

O gerador restrito foi ampliado para66 depois dessa captura. O arquivo produzido
coincide integralmente com o programa Samsung e executou no S926B por submit
próprio. Este avanço segue diretamente a documentação/experimentos64/65.

| Log | Entrada | Readback / resultado |
| --- | --- | --- |
| vendor66 | 13579BDF | 13579C21, VkFence e mismatches0 |
| prepare | 13579BDF | preparação PASS, sem CS |
| baseline65 | 13579BDF | 13579C20, fence/readback |
| constructed66 | 13579BDF | 13579C21, fence/readback |
| wrap66 | FFFFFFBE | 00000000, fence/readback |
| no-dispatch | 13579BDF | CAFEDEAD, fence e zero mudanças |

Cada positivo independente alterou exatamente uma palavra, guardas16383 intactas.
Baseline65 e constructed66 têm IBs idênticos para mesma entrada. USER_DATA2
contém a entrada original. Não há WRITE_DATA no IB independente. O programa
submetido por constructed66/wrap66/no-dispatch veio de constructed/add66.bin.

## ABI / retorno / contexto

Context1 novo por processo; BO list1 com handles1/2/3/4, prioridade0. BOs64KiB,
alinhamento4096: IB h1 VA0x08000000 RWX; saída h2 VA0x300080000 RW,
alvo0x300080040; programa h3 VA0x100240000 RWX; descritor h4 VA0x100050000 RW.
Metadata em0x100050140, origem zerada; restante dos bytes do programa preservado.
IB1024 bytes/256 DWORDs, alinhamentos32/32; COMPUTE IP1 instance0 ring1, rings0x7.
CS flags0, um chunk IB id1 length_dw8 flags0; array pointers uint64.
Syncobj nenhum, seqno1/WAIT_CS, timeout absoluto monotônico2s e externo15s.
CS/WAIT_CS raw0 errno0, wait status0. CACHESYNC GPU antes/CPU depois do fence.
Todos os submits independentes: hangs/reset/state2_flags/fault_count zero
antes/depois. Logs guardam chunks, endereços CPU, todos os DWORDs, raw returns,
errno, contexto e teardown. Sem falha de submit nesta série.

Captura vendor usa VkFence2s/timeout20s e hook existente; não fornece as consultas
extras de fault/contexto do probe independente. Dmesg antes/depois negado(exit1),
logcat kernel vazio e filtrado preservado. Sem root/reboot/limpeza de logs;
ausência de fault no contexto não equivale a diagnóstico global do kernel.

## Código / construção / artefatos

Build-reference permite AddConstant66 e validadores permitem
SGPU_EXPECT_ADD_CONSTANT=66, preservando defaults e exclusão com AddOne/AddTwo.
Gerador sgpu-constant-template.py agora aceita1/2/64/65/66, com source add2 e
outputs validados por SHA256 integral. Valores não observados são rejeitados.
Para65/66 o gerador usa o mesmo trecho/estado e varia somente o DWORD literal.

Snapshot da versão anterior do gerador preservado em
`../2026-09-07-constants-01/constructed/generator-snapshot.py`, cujo hash coincide
com o manifest original. Nova versão também preservada em
`constructed/generator-snapshot.py`. Nenhum manifest/BO/log antigo sobrescrito.
Os testes de proveniência usam esses snapshots para permitir evolução do tool.

Builds sob radv-xclipse940: build-reference-add66-20260907-01 e
build-shader-add66-20260907-01, fontes/manifests e SPIR-V/assembly da referência;
compilação/análise estática passaram. Remoto /data/local/tmp/radv-add66-20260907-01.
capture66 tem14 dumps/1576960 bytes. constructed contém cinco BOs, manifest e
snapshot do gerador. JSON adjacente a cada log preserva comando/horários/exit/hash.

SHA256 programa capturado/construído:
832D8FD3B91F5AD04EAF8E33C325019EE099D3373A08F17083EB6819B46DF4F3.
SHA256 probe:
A2196DD6D532F57532D5C65E2FE38AE6F25F9D250A8E768B460EAFE099F6CCC4.
identity.log confirma hashes remotos e firmware S926BXXSHDZH3.

Quatro auditorias novas em test_add66_evidence.py: delta literal/construção,
entrada/efeito/fence/contexto/IB, proveniência e controles. Total55 testes
direcionados passaram. São verificações das evidências salvas, não GPU no host.

## Refutado / limites / próximo bloqueio

Refutada neste template: necessidade de mudanças adicionais de programa/IB
para passar de65 para66. A interpretação do DWORD extra como literal é
sustentada por duas constantes e seus efeitos observados, mas não por valores
que usem os bytes superiores desse DWORD.

Próximo experimento informativo: constante0x12345678, mantendo índice16 e
recursos, para testar o campo completo de32 bits. Primeiro capturar/ comparar
o compilador; depois ampliar a transformação apenas se o programa/estado
confirmarem a previsão e validar entrada/resultado com wrap. Não generalizar
a todas as instruções a partir deste template.

Gerador continua dependente do programa-base Samsung. Compilador independente,
NIR/ACO, ISA/ABI geral, papel de USER_DATA1, cold boot, RADV e WSI pendentes.
