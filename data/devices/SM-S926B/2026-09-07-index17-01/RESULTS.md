# Correlação índice GLSL 16 → 17 — 2026-09-07

## Confirmado

Uma variante Samsung do shader escreve `words[17]`, em vez de `words[16]`.
No BO nativo de 65536 bytes, a única diferença é o byte +0x20: 0x40 → 0x44.
O DWORD correspondente muda de `E0684040` para `E0684044`.

O programa novo passou pelo submit próprio: fence concluído e exatamente uma
palavra alterada em `0x300080044`, em dois valores. A palavra 16 permanece
sentinel, incluída nas 16383 guardas verificadas. O IB independente é idêntico
ao baseline de índice 16 (mesmo valor push constant). Não há WRITE_DATA no IB
independente e o programa novo é carregado da captura, sem patch de instruções.

| Evidência | Resultado |
| --- | --- |
| vendor-index17.log | Samsung Vulkan, fence, índice 17, 13579BDF, mismatches=0 |
| index17-prepare.log | preparação sem CS, alvo +0x44 |
| baseline16-submit.log | submit próprio, índice 16, fence + 13579BDF |
| index17-submit.log | submit próprio, índice 17, fence + 13579BDF |
| index17-repeat.log | submit próprio, índice 17, fence + 2468ACE0 |
| index17-no-dispatch.log | fence, nenhuma palavra alterada, CAFEDEAD |

## Como a hipótese foi isolada

O estado anterior comprovava programa relocado e metadata separada, mas nenhuma
correlação de código nativo com uma alteração semântica do GLSL.
`reference.comp` ganhou OUTPUT_INDEX, default 16. Build com `-DOUTPUT_INDEX=17`
modifica somente o índice da escrita no shader. SPIR-V validado, assembly salvo.
O aplicativo de referência aceita um índice esperado opcional 17 para auditar
a saída; isso não altera o programa GPU. O probe próprio ganhou opção de
validação `SGPU_TARGET_INDEX=17`, que não participa da construção do IB.

Capture-17: programa h10 VA 0x100040000, mesmo tamanho/layout que capture-03.
Comparação integral dos dois arquivos prova uma única diferença de byte. A
metadata e todo o restante do BO são idênticos. O caminho independente mantém
a relocação para 0x100240000 e separação/zeragem de metadata já comprovadas.

Inferência limitada: o campo alterado em +0x20 está associado ao deslocamento
da escrita neste template. Não se afirma opcode AMD, máscara geral de offset,
limites de imediato, largura de instrução ou compatibilidade GFX10. Dois pontos
não demonstram linearidade geral. Ainda não geramos shader por compilador próprio.
Refutada neste caso: necessidade de mudar o IB/descritor para escrever em +0x44.

## Submit independente e observabilidade

Cada processo: context=1; BO list=1 com handles 1,2,3,4, prioridade 0.
BOs 65536 bytes, alinhamento 4096:

- IB h1 VA 0x08000000 RWX, tamanho 1024 bytes (256 DWORDs);
- saída h2 VA 0x300080000 RW, alvo +0x44 (baseline +0x40);
- programa h3 VA 0x100240000 RWX;
- descritor h4 VA 0x100050000 RW; metadata em +0x140, origem zerada.

IP COMPUTE=1, instance=0, ring=1, disponíveis=0x7; alinhamentos IB 32/32.
CS flags=0; um chunk IB id=1, length_dw=8, IB flags=0, pointers uint64.
Syncobj=nenhum; seqno=1/WAIT_CS, timeout absoluto monotônico 2s, externo 15s.
CS e WAIT_CS raw=0 errno=0 status=0 em todos os submits independentes.
CACHESYNC GPU antes e CPU após fence. Estado UAPI antes/depois em todos:
hangs=0/reset=0/state2_flags=0/fault_count=0. Logs completos incluem chunks,
endereços CPU, IB, raw returns/errno, guardas e teardown.

A execução de referência Samsung usa contexto 1, bo_list=0 no campo principal
e quatro chunks (IB, IB, id9, id6), todos com payload bruto no log. IBs capturados:
0x30002a000/192 bytes/flags40 e 0x300090000/224 bytes/flags0, IP1/ring1.
Fence Vulkan com timeout 2s; timeout externo 20s. É captura do ICD vendor, não
o protocolo completo do probe: não adicionamos consultas de contexto/fault à
referência nem decodificamos aqui todos os objetos apontados pelos chunks.
Essas lacunas não são preenchidas por inferência; a confirmação independente
posterior fornece contexto/fault/BO list/fence/readback explícitos.

Dmesg antes/depois negado, exit1 preservado. Logcat kernel vazio; filtrado salvo.
Não há visibilidade global completa de faults/resets. Sem reboot, root, limpeza
de logs ou sobrescrita de artefatos anteriores.

## Artefatos

- `capture-17/`: 14 BO snapshots, 1576960 bytes no total;
- `radv-xclipse940/build-reference-index17-20260907-01`: GLSL, SPIR-V, assembly,
  fontes capturador/referência, binários e manifest com OutputIndex=17;
- `radv-xclipse940/build-shader-index17-20260907-01`: probe, fontes e manifest,
  compilação/análise estática sem diagnóstico;
- diretório remoto novo `/data/local/tmp/radv-index17-20260907-01`;
- JSON adjacente a cada log: comando, timestamps, exitCode, SHA256;
- `test_index17_evidence.py`: comparação integral de código, hashes de build/log,
  efeito/fence/contexto, IB idêntico e controles. 32 testes direcionados passaram.

SHA256 programa índice17:
`96B5EC410855285BBFCD396A8D933D41653B3C685B3D634A14A0DE3D86EAA268`.
SHA256 probe:
`0D44750C7AE1698FAF0D26FD00BAC18B1C226C8D3F8D2728B3B4D1660CC8A752`.
Identidade/hash remoto confirmados em identity.log, firmware S926BXXSHDZH3.

## Ponto de parada / próximo bloqueio

Agora existem dois programas conhecidos, com uma diferença nativa mínima e
efeito correspondente confirmado por submit próprio. Próximo passo: terceira
variante de índice, escolhida para testar a hipótese de offset sem extrapolar
além do buffer; comparar a captura antes de qualquer edição/emissão nativa.
Depois investigar uma operação aritmética isolada para começar a separar
endereçamento de manipulação de dados. Backend independente, papel de USER_DATA1,
ABI geral, cold boot, RADV e WSI continuam abertos.
