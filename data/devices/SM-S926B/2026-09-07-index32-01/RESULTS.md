# Terceiro ponto de deslocamento nativo — índice 32

## Resultado em hardware

Índice GLSL 32 capturado do ICD Samsung e executado pelo submit próprio no
S926B. Dois valores passaram com fence/readback e 16383 guardas intactas;
controle sem dispatch concluiu fence sem alterar memória. Baseline índice16
também passou no mesmo build. Nenhuma instrução foi editada manualmente.

| Índice | DWORD nativo em +0x20 | Deslocamento de saída confirmado |
| --- | --- | --- |
| 16 | E0684040 | 0x40 |
| 17 | E0684044 | 0x44 |
| 32 | E0684080 | 0x80 |

Comparação integral dos BOs de 65536 bytes: somente o byte +0x20 difere.
O IB independente índice32 é idêntico ao baseline16 para o mesmo push constant.
Metadata, descritor, recursos e instruções restantes são preservados.
Isso sustenta a hipótese de deslocamento em bytes neste template, nos três
pontos testados. Não determina largura/máscara/limites gerais do campo, nome
do opcode, ISA AMD/GFX10 ou compatibilidade de um backend ACO.

## Experimentos preservados

- `vendor-index32.log`: Vulkan Samsung, índice32, 13579BDF, fence result0,
  mismatches0; captura anterior a CS em `capture-32/`;
- `prepare.log`: alvo 0x300080080, sem CS;
- `baseline16.log`: submit próprio, índice16, fence + 13579BDF;
- `submit32.log`: submit próprio, índice32, fence + 13579BDF;
- `repeat32.log`: índice32, fence + 2468ACE0;
- `no-dispatch32.log`: fence, CAFEDEAD, changed_words0.

Em cada submit independente: context1 novo por processo; BO list1, handles
1/2/3/4 com prioridade0. BOs de 64KiB/alinhamento4096:
IB h1 0x08000000 RWX; saída h2 0x300080000 RW; programa h3 0x100240000 RWX;
descritor h4 0x100050000 RW. Metadata em 0x100050140, origem no programa zerada.
Alvo índice32 0x300080080; índice16 0x300080040.

IB1024 bytes/256 DWORDs, alinhamento início/tamanho32/32. COMPUTE IP1 instance0
ring1, rings0x7. CS flags0, um chunk IB id1 length_dw8 flags0, pointers uint64.
Syncobj nenhum; CS seqno1/WAIT_CS, timeout absoluto monotônico2s e externo15s.
CS/WAIT_CS raw0 errno0, wait status0. CACHESYNC GPU antes/CPU após fence.
Todos os submits: hangs/reset/state2_flags/fault_count zero antes/depois.
Logs completos preservam endereços CPU/chunks, todos os DWORDs, errno e teardown.

A captura Vulkan tem a mesma limitação instrumental da série índice17: o hook
registra ioctls/chunks/BOs e a aplicação valida VkFence/memória, mas não adiciona
consultas explícitas de estado/fault ao contexto vendor. Não se atribui a ela
a telemetria do probe independente. Dmesg antes/depois negado (exit1), logcat
kernel vazio e logcat GPU filtrado preservado. Sem visibilidade kernel global.

## Código e proveniência

Opções limitadas de build/validação agora aceitam índice32 além de16/17.
Default16 preservado. A opção do probe muda somente a checagem CPU/alvo no log,
não o IB. Não se gera instrução presumida a partir dos três valores conhecidos.

Builds novos com snapshots/manifests:

- `radv-xclipse940/build-reference-index32-20260907-01`: OutputIndex32,
  SPIR-V validado, GLSL/assembly e aplicação/capturador;
- `radv-xclipse940/build-shader-index32-20260907-01`: probe e análise estática
  sem diagnóstico, SHA256
  `F0886AB53B1B7E11BC3CA581BEBF6B2D2144432378E140D2DE8A659B7B8A952D`;
- programa capturado SHA256
  `3EC4ED1B5FA28EBA35229252B5BF3B2E88200E97286FFBE49DC5FABA52700317`.

Remoto `/data/local/tmp/radv-index32-20260907-01`; capture-32 tem14 BO dumps,
1576960 bytes. identity.log confirma hashes e S926BXXSHDZH3. JSON adjacente a
cada log preserva comando, horários, exitCode e SHA256. Nenhuma evidência antiga
foi sobrescrita. Quatro auditorias novas em `test_index32_evidence.py`; total36
testes direcionados passaram. São auditorias de evidências, não GPU no host.

## Ponto de parada

Terceiro ponto confirmou a hipótese limitada de deslocamento sem alterar IB.
Refutada no caso índice32: necessidade de novo estado de recursos para esse
deslocamento. Ainda não há formato geral de instrução/compilador independente.

Próximo bloqueio: correlacionar manipulação de dados, não apenas endereçamento.
Experimento proposto: GLSL `value + 1u`, mesmo índice16, captura Samsung e
comparação antes do submit próprio. Separar valor push constant de resultado
esperado na auditoria CPU, para não confundir mudança de entrada com execução
da operação. Usar dois valores distintos e controle sem dispatch. Papel efetivo
de USER_DATA1, ABI geral, cold boot, RADV/ACO e WSI continuam pendentes.
