# Quasar — estado atual do port

> Documento histórico preservado na reorganização de 2026-10-03.
> Para o estado vigente, consultar [estado atual](../../../docs/current-status.md).

> **Snapshot histórico.** O índice vigente está em
> [`current-status.md`](../../../docs/current-status.md). Este arquivo preserva o estado e a
> ordem de evidências acumulada até os marcos de 2026-09-15.

Este é o índice técnico vigente. Os relatórios de experimento preservam os
logs completos; capítulos anteriores que dizem “não demonstrado” são históricos
e devem ser lidos na data indicada.

## Último estágio comprovado

NIR → XIR → sessão persistente, alias SSBO[16] += 1, sem feedback CPU.
Pipeline CPU destruído antes do CS; 49 submits, 88 host, 174 auditorias.
Próximo bloqueio: rebind de programa mantendo o buffer, hoje fixo na sessão.
[Estado vigente](../../../data/devices/SM-S926B/2026-09-15-nir-persistent-01/RESULTS.md).

### Etapas anteriores

BOs persistentes e acumulação nativa in-place sem realimentação CPU comprovados.
53 submits (1 erro de referência proposital), 76 host, 170 auditorias.
[Estado vigente](../../../data/devices/SM-S926B/2026-09-15-session-01/RESULTS.md).

Construtor SPIR-V/NIR encapsulado: 43 submits (40 comparativos, 3 legado),
76 checks host e 166 auditorias. Programa pertencente ao pipeline; NIR temporário
liberado na API. Próximo: lifetime de recursos GPU persistentes.
[Retomada](../../../data/devices/SM-S926B/2026-09-15-nir-constructor-01/RESULTS.md).

2026-09-15: cliente NIR integrado ao pipeline XIR reutilizável. 40 submits
comparativos após sobrescrever as entradas do chamador; 76 checks host e
162 auditorias. [Retomada](../../../data/devices/SM-S926B/2026-09-15-pipeline-nir-01/RESULTS.md).

XIR com offsets em bytes e contrato de recurso separado, NIR→XIR→emitter→GPU:
40 submits comparativos,76 host,159 auditorias. Código ativo em quasar/;
builds/cache históricos em archive/radv-xclipse940/. NIR não ampliado.
[Estado vigente](../../../data/devices/SM-S926B/2026-09-14-xir-resource-01/RESULTS.md).

256KiB/bit17:20000 e predições20004/20008,40 submits,76 host,155 auditorias.
Regressões64/128/push66 preservadas; próximo3fffc; NIR fechado.
[Estado vigente](../../../data/devices/SM-S926B/2026-09-14-ab-resource256-01/RESULTS.md).

B em1fffc (índice32767): predição sem captura,4 casos GPU completos,76 host,
150 auditorias. Regra128 acrescenta só esse ponto; não libera intervalo/NIR.
Próximo: baseline de dados256KiB antes de testar bit17/offset20000.
[Estado vigente](../../../data/devices/SM-S926B/2026-09-14-ab128-lastword-01/RESULTS.md).

2026-09-14: recurso128KiB, bit16 de B,10000/10004/10008 com fence/readback,
wrap/guards/control;36 submits incluindo regressões.76 checks NIR,147 auditorias.
Somente três pontos novos na API opt-in; largura total desconhecida e NIR fechado.
[Estado vigente](../../../data/devices/SM-S926B/2026-09-14-ab-resource128-01/RESULTS.md).

A/B model02: novas fronteiras, B com base relocada, regressões0/1/2/push66;
40 submits,76 checks host e141 auditorias. Limite ISA permanece desconhecido.
[Estado vigente](../../../data/devices/SM-S926B/2026-09-12-ab-model-02/RESULTS.md).

Regra A/B opt-in validada em nove novos índices; limite recurso64KiB separado
do limite ISA desconhecido.76 checks NIR host,138 auditorias, teste C do domínio.
[Estado vigente](../../../data/devices/SM-S926B/2026-09-12-ab-review-01/RESULTS.md).

NIR→encoder→GPU validado em4/63/64/1023/1024/1025;76 checks host e135 auditorias.
Não mais limitado a NIR0/1/2; continuam apenas pontos observados, não ranges.
[Estado vigente](../../../data/devices/SM-S926B/2026-09-12-index1025-review-01/RESULTS.md).

1023/1024 executados por emitter/API; encontrada mudança de forma no limiar
semântico0x1000. Stride4/16 gera bytes iguais para mesmo endereço físico.
61 checks host,132 auditorias. [Estado vigente](../../../data/devices/SM-S926B/2026-09-12-ten-steps-01/RESULTS.md).

SSBO63/64 via encoder/API, oito casos passaram; NIR continua0/1/2. Comparação
integral e carry registrado; sem liberar intervalos ou supor máscara.
[Retomada](../../../data/devices/SM-S926B/2026-09-09-carry-review-01/RESULTS.md).

Hardware novamente validado: NIR/Mesa -> SSBO[2]+1 -> encoder -> fence/readback,
incluindo índice calculado e regressão push+66. 61 checks host,126 auditorias.
[Estado vigente](../../../data/devices/SM-S926B/2026-09-08-index2-gpu-01/RESULTS.md).

Atualização de frontend, validada offline: Mesa folding/algebraic em ciclo,
57 checks host e123 auditorias; seis formas novas geram bytes idênticos aos
casos diretos. ADB ausente; não é nova prova GPU nem generalização de offsets.
[Retomada atual](../../../data/devices/SM-S926B/2026-09-08-upstream-reuse-host-01/RESULTS.md).

NIR input[1]+1 executado pelo encoder/API próprios. Descoberta, implementação
e integração foram documentadas separadamente. 36 checks host,120 auditorias,
regressões SSBO0+2/push+66 e comparações legado passaram. Próximo bloqueio:
offsets maiores/composição ainda sem evidência, não compilador genérico.
[Estado mais recente](../../../data/devices/SM-S926B/2026-09-08-three-steps-03/RESULTS.md).

NIR SSBO integrado e executado: +1/+2/cópias, referência semântica push e
regressão push+66 passaram;116 auditorias. Índices e recursos ainda fixos.
[Estado vigente](../../../data/devices/SM-S926B/2026-09-08-nir-ssbo-gpu-01/RESULTS.md).

Encoding SSBO +1/+2 agora executado pelo emitter/API próprios, com wrap,
input preservado, guards e no-dispatch; regressão push passou. NIR ainda não
conectado a esse modo. [Retomada](../../../data/devices/SM-S926B/2026-09-08-ssbo-encoding-01/RESULTS.md).

Referência nova (não backend próprio): leitura SSBO +1/+2 capturada, executada
e comparada; wrap passou. Antes de integrar, adaptar explicitamente convenção
de argumentos SH[2e42]/SH[2e13] e inicialização do BO input.
[Ponto de retomada](../../../data/devices/SM-S926B/2026-09-08-ssboread-reference-01/RESULTS.md).

Avanço posterior: shader com cópias locais executado via NIR, embora rejeitado
pelo parser antigo. Comparação com SPIR-V direto equivalente passou, incluindo
wrap, guards e controles. [Estado vigente](../../../data/devices/SM-S926B/2026-09-08-nir-copy-gpu-01/RESULTS.md).

Atualização 2026-09-08: Mesa spirv_to_nir -> NIR -> lowering Xclipse ->
emitter -> SGPU -> fence/readback comprovado para +1/+2/+66/+0x12345678. Ambos os
frontends passaram em duas entradas, wrap e no-dispatch; 32 submits total.
98 auditorias e 23 checks host passaram. Limites de ISA/SSBO permanecem;
dmesg indisponível e falha ADB acidental no +2 preservada/recuperada.
[Retomada vigente NIR](../../../data/devices/SM-S926B/2026-09-08-nir-gpu-01/RESULTS.md).

Pipeline restrito sgpu_pipeline_create/dispatch/destroy agora mantém programa
nativo próprio. Testado no S926B com SPIR-V original sobrescrito após criação:
duas chamadas positivas com fence/readback, binding1 rejeitado antes da GPU e
controle sem dispatch passaram. 88 testes de evidência aprovados.
[Retomada vigente](../../../data/devices/SM-S926B/2026-09-07-pipeline-01/RESULTS.md).

O compilador Samsung foi capturado para o literal `0x12345678`: o BO nativo
mudou somente em `+0x10`, de `0x00000042` para `0x12345678`. O emissor C e o
template offline reproduzem os 64 KiB; submits diretos e o fluxo SPIR-V → IR →
emissor → API executaram no S926B com fence/readback, wrap e controle negativo.
[Captura](../../../data/devices/SM-S926B/2026-09-07-literal12345678-01/RESULTS.md),
[emissor](../../../data/devices/SM-S926B/2026-09-07-literal12345678-02/RESULTS.md),
[SPIR-V](../../../data/devices/SM-S926B/2026-09-07-literal12345678-03/RESULTS.md).

Nesta sessão o ciclo de recursos e submit foi extraído para
`radv-xclipse940/src/sgpu_submit.c`, exposto por `include/sgpu_submit.h` e
chamado tanto pelo probe quanto por `tools/sgpu-submit-client.c`. No S926B, uma
chamada de preparação e dois submits positivos retornaram `CS_SUBMIT raw=0`,
`WAIT_CS raw=0`, fence concluída e exatamente uma palavra alterada; o controle
sem dispatch teve fence, mas zero alterações. A mesma execução foi repetida em
um único processo com programa em memória do chamador, e todas as quatro
chamadas fecharam o fd. Variantes com VAs relocadas e SPIR-V compacto passaram.
[Relatório e logs](../../../data/devices/SM-S926B/2026-09-07-submit-api-01/RESULTS.md).
Uma repetição isolada forneceu o descritor por memória do chamador (sem
`split_metadata`) e obteve `11223344 → 11223386` com fence/readback.
[Descritor instrumentado](../../../data/devices/SM-S926B/2026-09-07-descriptor-api-02/RESULTS.md).

Frontend SPIR-V restrito extrai push uint32 + constante → store SSBO, gera IR
e usa o emissor C. Execução GPU confirmada para+1/+66, inclusive IDs renumerados,
wrap e controle negativo. Rejeita dez fixtures antes de abrir o render node.

Emissor C `sgpu_program_emit_add` gera o kernel restrito sem carregar capturas.
O executável Android constrói programa/metadata/descritor e executa+1/+65/+66,
com fence/readback/wrap e controle negativo. Cinco saídas do emissor C foram
comparadas integralmente às capturas. Ainda não há frontend SPIR-V/NIR geral.

Programa+66 construído localmente passou com fence/readback e wrap. Seu literal
em+0x10 é42, única diferença para+65. Naquele marco, o gerador restrito aceitava
1/2/64/65/66; a captura posterior de `0x12345678` confirmou a forma literal
completa, ainda dependente do programa-base Samsung.

Constantes64/65 confirmaram duas representações: DWORD8000C002 para64 e
8000FF02 seguido de DWORD41 para65. Ambas executaram com fence/readback/wrap e
controle negativo. Gerador offline restrito reproduziu1/2/64/65 a partir do
template+2, com hashes idênticos às capturas; o arquivo+65 construído também
executou. Isso ainda depende do programa-base Samsung.

No SM-S926B (Xclipse 940, serial ADB `RQCWC05E23D`) foram comprovados:

```text
GEM_CREATE/GEM_MMAP → VA_MAP → BO_LIST_CREATE
→ IB COMPUTE ring 1 → DRM_IOCTL_AMDGPU_CS
→ seqno + WAIT_CS/fence → CACHESYNC para CPU → readback
```

O IB próprio contém estado compute, `DISPATCH_DIRECT` e `ACQUIRE_MEM`. Um
programa de compute compilado pelo ICD Samsung escreveu um valor controlado no
BO de saída. Quatro submits independentes passaram; um controle sem dispatch
teve fence concluído, mas nenhuma palavra alterada. O resultado é execução de
shader observável, não apenas `ioctl()==0`.

Depois, a saída foi movida para `0x300180000` e `0x400180000`, e o descritor
para `0x100150000`; todas as variantes passaram. Um descritor de 16 bytes
construído pelo probe também passou. O programa e sua metadata ainda usam o BO
capturado, mas agora também executaram em `0x100240000`: dois valores com
fence/readback e controle sem dispatch passaram. Foram ajustados PGM_LO,
USER_DATA1 e um DWORD em +0x140; instruções intactas. As convenções de USER_DATA
e o papel da metadata ainda não estão generalizados.

Depois, o bloco +0x140 foi copiado para 0x100050140 no BO de descritores e a
origem zerada. Dois valores com fence/readback e controle negativo passaram.
A co-localização com código não é necessária neste teste; o consumo efetivo
da cópia nova pelo shader não foi demonstrado.

A variante GLSL índice17 também passou por submit próprio, em dois valores.
Uma única diferença de byte no BO nativo (+0x20: 40→44) correspondeu à escrita
em +0x44 em vez de +0x40, com IB idêntico. Correlação limitada, não ISA geral.

Índice32 também confirmado: byte +0x20 = 0x80, escrita em +0x80, restante do BO
idêntico; dois valores com fence/readback e controle negativo. Três pontos são
consistentes com deslocamento em bytes, ainda sem formato geral da instrução.

Soma `value + 1u` confirmada em três entradas (incluindo FFFFFFFF→0), fence,
guardas e controle negativo. Mesmo IB do baseline, programa Samsung diferente;
entrada e resultado esperado separados. Não há identificação geral do opcode.

Add2 também passou: só byte +0x0d difere de add1 (81→82); três entradas,
incluindo FFFFFFFE→0, fence/readback e controle negativo. Campo de constante
correlacionado para1/2, sem intervalo/codificação geral demonstrados.

## O que está confirmado

| Camada | Evidência atual |
| --- | --- |
| Identidade | DRM `sgpu`/amdgpu UAPI, device `0x73a0`, family 147, CU 12, wave 32; Vulkan Samsung `0x144d:0x02600200` |
| Memória/VM | BO GTT 64 KiB, CPU mmap, VA map/unmap; IB precisa de `READ|WRITE|EXECUTABLE` |
| BO list/chunks | Lista explícita de quatro BOs; chunks são array de ponteiros `uint64_t`; chunk IB 32 bytes |
| Queue | COMPUTE IP 1, instance 0, ring 1; rings reportados `0x7`, alinhamento IB 32/32 |
| Submit | CS raw/errno preservados, seqno retornado; `WAIT_CS` com prazo absoluto monotônico |
| Completion | Fence concluído (`status=0`) e CACHESYNC antes do readback |
| GPU effect | Exatamente uma palavra escrita; guardas intactas; soma `+1u/+2u` e wrap uint32 confirmados |
| Shader path | Programas capturados do submit Samsung; bytes preservados e executados por submit próprio |
| Relocação parcial | Saída, descritor, programa e metadata relocados nos endereços testados |

## O que foi refutado ou permanece aberto

- R/W sem X no IB não é suficiente: a primeira tentativa causou `ECANCELED`,
  reset de contexto e fault em `0x08000000`. Acrescentar apenas X resolveu.
- `CS_SUBMIT` retornar zero não prova execução; os testes exigem fence e efeito
  de memória. Syncobj sinalizado pela CPU continua não sendo fence de GPU.
- Não foi demonstrado que Xclipse é AMD/GFX10 em ISA, apesar dos nomes e IDs da
  superfície UAPI. Os nomes de registradores são correlação do source Samsung,
  não prova de compatibilidade AMD genérica.
- Não há compilador ACO/NIR para Xclipse, relocação de código/metadata geral,
  shader produzido por um compilador independente, shader em cold boot,
  rendering, WSI, ou integração RADV/Eden.
- Dmesg não foi acessível ao usuário shell; logcat filtrado não trouxe diagnóstico
  GPU útil. “Sem fault” significa apenas consultas UAPI antes/depois de cada
  contexto bem-sucedido.

## Artefatos principais

- [API de recursos/submit e execução](../../../data/devices/SM-S926B/2026-09-07-submit-api-01/RESULTS.md)
- [Descritor fornecido pelo chamador](../../../data/devices/SM-S926B/2026-09-07-descriptor-api-02/RESULTS.md)
- [Literal 32-bit capturado/emissor](../../../data/devices/SM-S926B/2026-09-07-literal12345678-01/RESULTS.md)
- [SPIR-V e template offline do literal](../../../data/devices/SM-S926B/2026-09-07-literal12345678-03/RESULTS.md)
- [Contrato do backend](../../../quasar/include/sgpu_submit.h)
- [Cliente de chamadas repetidas](../../../quasar/tools/sgpu-submit-client.c)

- [Frontend SPIR-V e execução](../../../data/devices/SM-S926B/2026-09-07-spirv-01/RESULTS.md)
- [API da IR/frontend](../../../quasar/include/sgpu_shader.h)

- [Emissor C e execução sem arquivos](../../../data/devices/SM-S926B/2026-09-07-emitter-01/RESULTS.md)
- [API de emissão](../../../quasar/include/sgpu_program.h)

- [Literal66 construído e executado](../../../data/devices/SM-S926B/2026-09-07-add66-01/RESULTS.md)

- [Constantes64/65 e construção restrita](../../../data/devices/SM-S926B/2026-09-07-constants-01/RESULTS.md)
- [Gerador de template](../../../quasar/tools/sgpu-constant-template.py)

- [Shader e dispatch](../../../data/devices/SM-S926B/2026-09-07-shader-01/RESULTS.md)
- [Relocação do programa](../../../data/devices/SM-S926B/2026-09-07-program-01/RESULTS.md)
- [Separação de metadata](../../../data/devices/SM-S926B/2026-09-07-metadata-01/RESULTS.md)
- [Correlação índice17](../../../data/devices/SM-S926B/2026-09-07-index17-01/RESULTS.md)
- [Terceiro ponto índice32](../../../data/devices/SM-S926B/2026-09-07-index32-01/RESULTS.md)
- [Soma uint32](../../../data/devices/SM-S926B/2026-09-07-add1-01/RESULTS.md)
- [Constante add2](../../../data/devices/SM-S926B/2026-09-07-add2-01/RESULTS.md)
- [Relocação e descritor](../../../data/devices/SM-S926B/2026-09-07-relocation-01/RESULTS.md)
- [CS/IB inicial](../../../data/devices/SM-S926B/2026-09-07-cs-01/RESULTS.md)
- [Probe shader](../../../quasar/tools/sgpu-shader-probe.c)
- [Construtor de IB](../../../quasar/tools/sgpu-shader-ib.h)
- [Capturador de ioctls](../../../quasar/tools/sgpu-capture-ioctl.c)
- [Auditorias](../../../quasar/tests) (`test_*_evidence.py`)

Os dezessete auditores de evidência somam 85 testes direcionados,
todos aprovados. A descoberta automática de toda a pasta ainda inclui testes
históricos que exigem argumentos do script ou caminhos legados; isso não invalida
os auditores direcionados e está registrado como manutenção separada.

## Próximo bloqueio técnico

Atualização pipeline-01: o objeto CPU de pipeline já existe e foi testado.
Próximo passo concreto: ownership e reuso do BO de saída/binding entre submits;
o backend ainda recria BOs/contexto em cada chamada. Preservar o layout conhecido
antes de testar ranges/offsets variáveis. O texto abaixo descreve a etapa anterior.

O próximo bloqueio é substituir o contrato fixo por objetos de pipeline,
descritor e recursos com validação incremental. A API reutilizável já aceita o
programa por memória e preserva fence/erros/instrumentação; frontend SPIR-V/IR
restrito está testado. Depois será necessário ampliar a IR sem assumir ISA AMD,
seguido de integração RADV/Eden. A expansão geral de constantes/ISA não é
pré-requisito para a API, mas continua bloqueio para shaders arbitrários.

O bloco apontado por `USER_DATA1` foi separado, mas seu papel continua aberto. A relocação conjunta do programa/metadata passou dentro da região alta 1; a necessidade individual de cada ponteiro ainda não foi provada. Depois da constante maior, avaliar um subconjunto restrito de instruções; só então um backend NIR/ACO. Cada variação deve alterar uma hipótese por vez e manter o protocolo de fence/readback/recovery.

## Reprodução

Os scripts `build-reference.ps1` e `build-shader.ps1` recusam diretórios de saída
existentes. Os relatórios listam VAs, BO handles, lista, chunks, IP/ring, fence,
timeout, retornos brutos, contexto, faults e hashes. Experimentos novos devem
usar diretório local/remoto e labels novos; nenhum artefato anterior deve ser
sobrescrito.
