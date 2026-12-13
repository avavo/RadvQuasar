# RDR2 deferred-memory error — historical report (2 November 2026)

## Current status (13 December 2026)

This report concerns the separately reported `ERR_GFX_D3D_DEFERRED_MEM` on an
unidentified second device. It is not the same evidence as the S2MPU write and
watchdog reset recorded on the SM-S926B with v0.4.9h/i. The 2 GiB/8 GiB heap
query below was made on the laboratory SM-S926B and does not diagnose the
second phone. No current-device reproduction or confirmed fix is recorded.
See the [newer reset and regression review](rdr2-reinicio-jim-20261212.md).

---

O usuário relatou que o jogo antes abria e agora mostra
`ERR_GFX_D3D_DEFERRED_MEM`. A [Rockstar](https://support.rockstargames.com/articles/1qb0sh7uE9KC8zVpFoma1R/red-dead-redemption-2-crashing-with-error-err_gfx_d3d_deferred_mem)
classifica essa mensagem como falta de memória. O nome não identifica sozinho
a alocação que falhou, RAM física esgotada, renderer selecionado ou ação do lmkd.
É uma regressão relatada, distinta dos hangs antigos `ERR_GFX_STATE`.
O usuário esclareceu que a falha acontece em **outro aparelho**, não no
SM-S926B conectado ao laboratório. Modelo, driver e configuração desse outro
aparelho ainda não foram confirmados.

## Consulta do driver no aparelho de laboratório

No WinXclipse foi encontrado o slot `quasar-v0.4.9`, biblioteca SHA-256
`1a0dcffe7b510d33d79e216b7f31a4bedc9d9f1b56ac70bb1c0b7a58eb2be58c`.
Sua própria consulta Vulkan identifica Mesa **26.3.0-devel**; não é a nova
biblioteca Mesa 27 desta atualização. O container encontrado se chama
“Resident Evil Requiem”. Depois da consulta, o usuário confirmou que o RDR2 com erro
está em outro aparelho. Essa consulta não identifica a biblioteca ou o heap
do aparelho afetado. Nenhum container foi alterado.

Uma consulta de propriedades físicas, sem criar VkDevice, alocar memória ou
submeter trabalho GPU, mediu o mesmo arquivo em dois processos:

| Ambiente da consulta | Heap principal informado | Heap protegido |
| --- | ---: | ---: |
| Sem override | 2 GiB | 64 MiB |
| `RADV_XCLIPSE_HEAP_MB=0` | 8 GiB | 64 MiB |

[Registro e hashes](../../reports/repository-refresh-20261102/public/rdr2-heap-query.json).
O teto de 2 GiB foi uma política de streaming do RE9. O
[snapshot histórico do RDR2](rdr2-vulkan/README.md#reprodução-local-e-captura-disponível)
registrou 4.340.289.536 bytes de BOs GPU. Isso torna o heap artificialmente
menor um suspeito para configurações que realmente o utilizem; não prova
que ele exista no outro aparelho nem que causou a falha relatada.
O driver não recusa alocações apenas por ultrapassarem esse teto, mas o
aplicativo e as camadas podem tomar decisões usando o tamanho anunciado.

Se o aparelho afetado também usar uma build com esse teto, um teste de uma
variável no atalho do **RDR2** é:

```ini
RADV_XCLIPSE_HEAP_MB=0
```

Informar 8 GiB não cria RAM física livre nem garante que o Android mantenha o
jogo vivo. O teste não deve zerar as configurações do RE9 ou apagar caches
como etapa automática. Falta reproduzir o jogo e capturar o primeiro retorno
de alocação antes de chamar esse override de correção confirmada.
O logcat recente consultado não continha a primeira falha causal do RDR2.

## O que havia feito o RDR2 rodar

A [investigação de outubro](rdr2-vulkan/README.md) documenta:

- Programação correta da base de scratch GFX11 para compute e fragment.
- Esperas PWS no caminho CB/DB do Xclipse 940.
- Espera da fila antes de destruir/substituir preâmbulos e BOs de scratch/rings.
- Prefetch de shaders via CP DMA desligado; com isso o teste lt2 durou cerca
  de 18 minutos sem erro GPU. Isso não equivale a validação do binário atual.

Esses caminhos permanecem na fonte atual. Separadamente, foi encontrado um
defeito nas chamadas do override legado: `RADV_XCLIPSE_HANG_WA=1` não alcançava
o helper após draw/dispatch/ray tracing quando `device->debug_after_draw`
estava falso. A condição foi restaurada nas três chamadas, sem alterar o
padrão 2. O teste executa o parser real e os predicados extraídos da fonte:
72 fixtures passam; modos 1/3 recuperam as três chamadas com debug desligado,
enquanto modo 2 e outros dispositivos preservam o comportamento anterior.

Esse reparo é de sincronização, não demonstra solução do `DEFERRED_MEM`.
Não se deve restaurar prefetch ou desligar as proteções de lifetime para tentar
resolver um erro de alocação. Também não se deve atribuir o erro atual ao novo
padrão BC6/BC7 sem confirmar que a nova biblioteca foi selecionada.

## Estado

Fonte corrigida, builds Debug/Perf e controles nativos passam. Não foi
substituído o driver selecionado, modificado o container ou declarado sucesso
de gameplay do RDR2. A identificação do outro aparelho/driver, a confirmação
do aplicativo/container e o teste causal do heap permanecem pendentes.
Temperaturas são registradas sem cortes
automáticos por bateria/temperatura e sem alterar controles térmicos do sistema.
