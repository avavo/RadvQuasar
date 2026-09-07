# Constante aritmética +1 / +2 — 2026-09-07

## Confirmado no hardware

`value + 2u`, índice16, passou no S926B por submit próprio. Comparação integral
do BO programa com add1: somente byte +0x0d muda 81→82; DWORD +0x0c muda
80008102→80008202. Todos os demais bytes dos 64KiB, inclusive metadata, são
idênticos. O estado de dispatch capturado também permaneceu igual.

| Log | Entrada | Readback | Evidência |
| --- | --- | --- | --- |
| vendor-add2 | 13579BDF | 13579BE1 | Samsung Vulkan, fence, mismatches0 |
| baseline-add1 | 13579BDF | 13579BE0 | submit próprio, fence, guardas intactas |
| add2 | 13579BDF | 13579BE1 | submit próprio, fence, guardas intactas |
| repeat | 2468ACE0 | 2468ACE2 | submit próprio, fence, guardas intactas |
| wrap | FFFFFFFE | 00000000 | submit próprio, fence, guardas intactas |
| no-dispatch | 2468ACE0 | CAFEDEAD | fence, nenhuma palavra alterada |

Prepare sem CS também passou. Positivos independentes alteram exatamente uma
palavra, 16383 guardas intactas. IBs de baseline-add1/add2 idênticos para mesma
entrada. USER_DATA2 mantém a entrada; resultado esperado é apenas auditoria CPU.
Não há WRITE_DATA no IB próprio. Não houve edição manual de instruções: programa
usado é a captura Samsung. Arquivos capturados anteriores foram preservados.

## Conclusão limitada

Último estágio era add1 com mudanças em vários DWORDs. O bloqueio imediato era
separar a constante das mudanças de código. A comparação add1/add2 isolou um
byte e o hardware confirmou o efeito correspondente. Refutada neste template:
necessidade de mudanças adicionais no programa/IB/recursos para somar2 em vez1.

O byte +0x0d, 81/82, está associado à escolha das constantes1/2 neste template.
Ainda é hipótese que seja um campo geral de operando imediato com codificação
80+n. Não estão comprovados máscara, intervalo, sinal, literal externo ou nome
de opcode. Não inferir ISA AMD/GFX10 nem compatibilidade ACO a partir disso.

## ABI / observabilidade

Por processo independente: context1; BO list1, handles1/2/3/4, prioridade0.
BOs65536 bytes/alinhamento4096: IB h1 0x08000000 RWX; saída h2 0x300080000 RW,
alvo0x300080040; programa h3 0x100240000 RWX; descritor h4 0x100050000 RW.
Metadata em0x100050140, origem zerada; restante do programa preservado.
IB1024 bytes/256 DWORDs, alinhamentos32/32. COMPUTE IP1 instance0 ring1,
rings0x7. CS flags0, um chunk IB id1 length_dw8 flags0, pointers uint64.
Syncobj nenhum; seqno1/WAIT_CS; deadline monotônico absoluto2s, timeout externo15s.
CACHESYNC GPU antes e CPU após fence. CS/WAIT_CS raw0 errno0 status0.
Todos os submits independentes: hangs/reset/state2_flags/fault_count zero
antes/depois. Logs registram handles/VAs, chunks/endereços CPU, todos os DWORDs,
retornos/errno, timeout, estado e teardown. Sem falha de submit nesta série.

Referência vendor: hook anterior registra ioctls/chunks/BOs, VkFence2s e timeout
externo20s. Não adiciona consultas explícitas de estado/fault no contexto vendor;
a telemetria completa acima é do probe independente. Dmesg antes/depois negado
(exit1 preservado), logcat kernel vazio e filtrado salvo. Sem root/reboot/limpeza
de evidências; ausência de fault UAPI não equivale a visibilidade global kernel.

## Artefatos / testes

Builds novos `radv-xclipse940/build-reference-add2-20260907-01` e
`build-shader-add2-20260907-01`, com fontes/manifest e SPIR-V/assembly para a
referência. Build AddTwo=true, OutputIndex16; AddOne e AddTwo mutuamente exclusivos.
Expectativa CPU via SGPU_EXPECT_ADD_TWO=1, igualmente exclusiva de ADD_ONE.
Compilação/análise estática passaram. Default anterior preservado.

Remote `/data/local/tmp/radv-add2-20260907-01`; capture-add2 tem14 BO dumps,
1576960 bytes. identity.log confirma firmware S926BXXSHDZH3 e hashes:

- programa: `0FF0149882D899C8DB6193E5CA3DA4F2816C979170D1AA6641E1606C58A147E7`;
- probe: `B33D93A8E1049E28E1FC392EED5CD3F9A1D82851B1EB88DB074A78DE11E5CA02`.

JSONs adjacentes preservam comando, horário, exitCode e SHA256 do log.
`test_add2_evidence.py`: quatro auditorias novas (delta de byte, entrada/efeito/
estado/IB, proveniência e controles); total45 testes direcionados passaram.
Esses testes auditam evidências salvas; não são novas execuções GPU no host.

## Parada / próximo bloqueio

Temos template aritmético +1/+2 com diferença mínima confirmada. Próximo passo
informativo: capturar uma constante maior, por exemplo65, para testar se a
codificação continua no mesmo campo ou exige outra representação. Não emitir
80+65 por hipótese: primeiro observar o compilador Samsung e estado/recursos.
Depois disso, delimitar um subconjunto de instruções/operandos com evidência
suficiente para um emissor restrito. Compilador independente, ABI/ISA geral,
papel de USER_DATA1, cold boot, RADV e WSI permanecem pendentes.
