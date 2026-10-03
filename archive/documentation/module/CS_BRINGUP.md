# Preparação para command submission — UAPI confirmado

> Histórico arquivado em 2026-10-03; [estado vigente](../../../docs/current-status.md).

> **Documento histórico de bring-up.** CS/WAIT, compute, pipeline persistente
> e rebind já foram comprovados. Para o estado vigente e o próximo trabalho
> RADV, consulte [`../../docs/current-status.md`](../../../docs/current-status.md)
> e o [relatório Vulkan/RADV/Quasar](../../../data/devices/SM-S926B/2026-09-19-radv-quasar-install-01/RESULTS.md).

> Marco vigente: programa também relocado para `0x100240000`, com dois valores,
> fence/readback e controle negativo. Ver [relocação do programa e próximo
> bloqueio](../../data/devices/SM-S926B/2026-09-07-program-01/RESULTS.md).

> Atualização posterior de 2026-09-07: shader conhecido também passou por CS próprio,
> com quatro readbacks e controle negativo sem dispatch. Ver
> [resultados e ABI do experimento](../../../data/devices/SM-S926B/2026-09-07-shader-01/RESULTS.md).
> O restante deste documento registra o marco anterior de WRITE_DATA.

## Atualização 2026-09-07: caminho mínimo comprovado

BO/lista/CS/WAIT_CS/readback passou quatro vezes no SM-S926B com WRITE_DATA do
autoteste Samsung. [Resultados e próximo bloqueio](../../../data/devices/SM-S926B/2026-09-07-cs-01/RESULTS.md).
IB exige mapeamento EXECUTABLE neste caminho: R/W causou fault na VA do IB e
WAIT_CS ECANCELED; acrescentar somente X permitiu fence e efeito de memória.
Não confundir esse marco do command processor com execução de shader.

O texto abaixo preserva o planejamento anterior, com as correções de ABI já
confirmadas nesta sessão. Perguntas antigas não devem ser tratadas como bloqueios
atuais: BO list explícita de dois BOs basta; KMD inclui PD; va_start é VA GPU;
IB WRITE_DATA funciona sem preamble; flags=0 e WAIT_CS bastam. IB vazio/NOP-only,
EMIT_MEM_SYNC e syncobj de GPU não foram testados.

O `sgpu-sync-probe` confirmou o contexto GFX/COMPUTE e syncobjs CPU. O probe
seguinte já fechou o contrato de IB/CS para WRITE_DATA e shader; a documentação
abaixo preserva o contrato e o raciocínio que levaram aos testes, não uma lista
de bloqueios ainda não resolvidos.

## Estruturas do header Samsung

`sgpu_drm.h` define `drm_amdgpu_cs` com:

- `ctx_id`: contexto criado por `AMDGPU_CTX_OP_ALLOC_CTX`;
- `bo_list_handle`: lista de residência (`0` não substitui uma lista quando o KMD
  exigir residência explícita);
- `num_chunks` e ponteiro `chunks`: array de ponteiros `uint64_t`, cada um apontando para `drm_amdgpu_cs_chunk`;
- `out.handle`: seqno da submissão, usado por WAIT_CS junto com contexto/IP/ring; não é handle de syncobj.

Cada chunk contém `chunk_id`, `length_dw` e ponteiro `chunk_data`. Para o primeiro
submit, o único chunk permitido deve ser `AMDGPU_CHUNK_ID_IB` (`0x01`), com
`length_dw = sizeof(struct drm_amdgpu_cs_chunk_ib) / 4` e:

```text
ib_data.flags       = 0              (sem PREEMPT, secure ou cache inventado)
ib_data.va_start    = VA do IB, alinhado a 32 bytes
ib_data.ib_bytes    = múltiplo de 32, limitado ao BO do IB
ib_data.ip_type     = AMDGPU_HW_IP_COMPUTE (1) para o primeiro teste
ib_data.ip_instance = 0
ib_data.ring        = 0              (bit 0 está em rings 0x7)
```

O header expõe `AMDGPU_CHUNK_ID_SYNCOBJ_OUT` (`0x05`) e
`drm_amdgpu_cs_chunk_syncobj` para associar a conclusão a um syncobj. Isso deve
ser adicionado posteriormente; o primeiro IB já usa fence de sequência e WAIT_CS,
sem chunk extra de sincronização. O `AMDGPU_CHUNK_ID_FENCE` legado (`0x02`)
usa um BO e offset; não deve ser misturado ao chunk syncobj no primeiro experimento.

## O que ainda precisa ser descoberto

O UAPI confirma os tamanhos e campos, mas não confirma a semântica do PM4 do
Xclipse. Antes de enviar qualquer pacote é necessário obter um IB aceito pelo
KMD/firmware. As perguntas concretas são:

1. O ring COMPUTE 0 aceita um IB vazio, um `NOP` ou exige preamble?
2. A lista de BO precisa incluir o próprio IB, o BO de saída e o page-directory?
3. O endereço `va_start` é o VA do BO mapeado ou um endereço físico/CPU?
4. `AMDGPU_IB_FLAG_EMIT_MEM_SYNC` é aceito ou causa comportamento específico SGPU?
5. O KMD exige `AMDGPU_CHUNK_ID_BO_HANDLES` (`0x06`) apesar de `bo_list_handle`?
6. A fence aparece em `out.handle`, em syncobj ou somente em `WAIT_CS`?
7. Como um IB inválido é rejeitado e como o contexto é recuperado?

O submit deve ser instrumentado com retorno bruto, `errno`, timeout, dmesg antes/depois,
estado do contexto e contagem de faults. Um teste que apenas retorna zero do ioctl
sem esperar fence não prova execução.

## Sequência segura do próximo probe

```text
DEV_INFO/HW_IP_INFO
→ CTX_ALLOC + CTX_QUERY_STATE
→ BO GTT para IB + BO GTT para saída
→ VA_MAP de ambos (R/W; IB também X se o KMD exigir)
→ BO_LIST_CREATE com os dois handles
→ montar chunk IB COMPUTE ring 0
→ CS ioctl com timeout externo curto
→ WAIT_CS ou SYNCOBJ_WAIT
→ ler estado do contexto e page faults
→ CPU readback do BO de saída
→ VA_UNMAP → BO_LIST_DESTROY → CTX_FREE
```

O primeiro IB deve ser gerado por um construtor testável, com tamanho/alinhamento
verificados antes do ioctl. O payload PM4 deve ser fornecido por evidência do KMD
ou por um shader conhecido; não se deve copiar pacotes da PAL apenas porque o
device reporta GFX 10.0. Um timeout ou reset deve abortar o experimento e deixar
o aparelho estável antes de variar um campo.

## Estado após a sessão de 2026-09-06

No aparelho, rings foram confirmados como GFX `0xf` e COMPUTE `0x7`, alinhamento
de IB `32/32`. Contexto normal e syncobjs CPU passaram. Não houve CS, IB, PM4,
fence de GPU ou readback de shader. O trabalho restante é justamente validar o
contrato acima com um IB controlado e recuperável.
