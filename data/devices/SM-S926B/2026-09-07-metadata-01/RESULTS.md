# Metadata fora do BO programa — 2026-09-07

## Confirmado no S926B

O shader conhecido executou com o bloco de 16 bytes originalmente em
programa+0x140 copiado para outro BO e com o bloco original zerado. Fence e
readback passaram para dois valores; todas as 16383 guardas permaneceram
intactas. Não houve alteração das instruções ou desmapeamento da VA original.

Último estágio anterior: programa relocado para 0x100240000. Bloqueio abordado:
separar o bloco apontado por USER_DATA1 sem presumir sua semântica/ISA.

| Log | Mudança isolada | Resultado |
| --- | --- | --- |
| split-prepare | cópia em outro BO, sem submit | preparação PASS |
| baseline-submit | metadata junto ao programa | fence + 13579BDF |
| split-submit | cópia nova e USER_DATA1 novo; original intacto | fence + 13579BDF |
| split-zero-submit | somente zerar os 16 bytes originais | fence + 13579BDF |
| split-zero-repeat | somente trocar o valor esperado | fence + 2468ACE0 |
| split-zero-no-dispatch | remover dispatch | fence, CAFEDEAD, 0 palavras alteradas |

Em cada submit, CS raw=0 errno=0, seqno=1; WAIT_CS raw=0 errno=0 status=0.
Consultas antes/depois: hangs=0, reset=0, state2_flags=0, fault_count=0.
Não houve falha de submit nesta série.

## Valores e ABI limitada

Context=1 por processo novo; BO list=1, quatro handles com prioridade zero:

- 1: IB VA 0x08000000, RWX;
- 2: saída VA 0x300080000, RW, alvo 0x300080040;
- 3: programa VA 0x100240000, RWX;
- 4: descritor VA 0x100050000, RW, bloco novo em 0x100050140.

BOs 65536 bytes/alinhamento 4096. O pool de descritores é construído e zerado;
seus primeiros 16 bytes descrevem a saída. O novo bloco em +0x140 não os toca.
USER_DATA1 muda de 0x00240140 para 0x00050140. A cópia contém os DWORDs
`00050140 00100001 00000000 0003DFAC`: apenas o primeiro é ajustado à nova VA.
Todos os outros campos de IB permanecem iguais ao baseline, confirmado por
comparação dos 256 DWORDs. Zerar a origem não altera o IB.

IB de 1024 bytes, alinhamento início/tamanho reportado 32/32; COMPUTE IP=1,
instance=0, ring=1, disponíveis=0x7. CS flags=0; um chunk IB id=1 length_dw=8,
flags IB=0; pointers de chunks uint64. Syncobj=nenhum, fence por CS seqno/WAIT_CS.
Timeout absoluto monotônico de 2s e externo de 15s. CACHESYNC GPU antes do CS e
CPU após fence. Logs preservam handles/VAs, todos os DWORDs, ponteiros de
chunks, retornos brutos/errno, estados e teardown.

O probe verifica que todo o BO programa fora de [0x140,0x150) permanece igual
ao snapshot carregado. Os campos `program_changed_dwords`, `user_data1` e
`shader_bytes_unchanged` anteriores à linha `metadata_mode` descrevem a etapa
de relocação do programa **antes** da separação; o IB e `metadata_mode` registram
o estado final submetido. `shader_attempted=1` em prepare é rótulo histórico;
`CS_not_called` e `fence_completed=0` deixam explícito que não houve submit.

## Refutado e ainda hipótese

Refutada para este shader: necessidade de conservar os 16 bytes de metadata
na posição original do BO programa. A execução com cópia separada é comprovada.
Não foi comprovado que o shader consuma essa cópia: USER_DATA1 pode estar sem
uso neste programa. Não foi removida toda metadata, nem comprovado descritor
autorreferente, stride, alcance de acessos ou ABI geral de recursos.

As máscaras de buffer encontradas em headers de outras gerações não bastam
para afirmar o significado do bloco Xclipse; não foram usadas para modificar
seus demais campos. Não houve interpretação nem emissão de instruções AMD
presumidas. Programa permanece compilado pela Samsung, sem backend independente.

## Artefatos e verificações

Build `radv-xclipse940/build-shader-metadata-20260907-01`: snapshots C/header,
manifest, compilação -Wall -Wextra -Werror e análise estática sem diagnóstico.
Executável SHA256 `FFB13F97586543AEC5F6C4A26DA6B2306CFE8100551946ABE4AB29C2BDBB255A`.
Remoto `/data/local/tmp/radv-metadata-20260907-01/sgpu-shader-probe`.
Snapshot programa preservado, SHA256
`8D8B8AF7C575A21887D9B3D84131C1375560C9EA566165515EE4C42269C409F4`.
`identity-before.log` confirma hashes e firmware S926BXXSHDZH3.

Cada JSON adjacente registra comando completo, horário, exitCode e hash do log.
Dmesg antes/depois negado (exit 1 preservado); logcat kernel vazio. Logcat GPU
filtrado preservado, sem diagnóstico útil de fault/reset. Sem root/reboot ou
limpeza de evidências. Estados UAPI não substituem visibilidade global do kernel.

Cinco novos testes em `test_metadata_evidence.py`: hashes/proveniência,
completion/readback/contexto, mudança única do IB, bloco original zerado e
controles. Total: 27 testes direcionados passaram; são auditorias no host,
não novas execuções GPU.

## Parada / próximo bloqueio

Programa e bloco +0x140 já podem estar em BOs distintos nos endereços testados.
Próximo passo mais informativo: compilar uma variante do GLSL com somente o
índice de saída alterado (16 para 17), capturar e comparar os bytes nativos.
Isso começa a correlacionar instruções com efeito observado sem adivinhar ISA.
Separadamente, o uso efetivo de USER_DATA1 continua aberto; não desmapear
ponteiros para tentar prová-lo por fault. RADV/ACO, cold boot e WSI pendentes.
