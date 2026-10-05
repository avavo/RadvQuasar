# RDR2 diag2 — isolamento de materialização no winsys

EXP-RDR2-QUEUEAVAILABLE-20261005. S926B / Xclipse 940, ADB, sem root,
host Windows/NDK r29. 2026-10-05, America/Sao_Paulo (UTC−03).
Mesa `26.3.0-devel` / `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.
Nenhum jogo aberto durante as sondas; o usuário encerrou o RDR2.

**PROVEN:** guard do diag1 bloqueia até a conclusão da GPU; o candidato
espera apenas existência do fence. **ERR_GFX_STATE resolvido: NOT PROVEN.**
A causa física do [hang capturado](../2026-10-05-rdr2-diag1-20/RESULTS.md)
continua OPEN.

## Uma variável

[Patch](../../../../quasar/radv-integration/mesa-26.3-devel/rdr2-diag1-20261005/winsys-available-ab.patch)
sobre geom2 + recorder/marcador do diag1. Muda somente
`ac_drm_syncobj_wait_materialized` para timeline wait ponto zero com
WAIT_FOR_SUBMIT|WAIT_AVAILABLE. Timeout continua 5 s; sem provider ou
operação não suportada (EINVAL/EOPNOTSUPP) usa o guard antigo.
O código de erro continua sendo propagado; não há export sem fence existente.
O guard do runtime Vulkan não muda. Marker `diag3-queueavail / 0025`.

Origem conceitual: A/B histórico diag3-avail, atribuído a JimVulkan 56c6729.
Não aplicamos sua outra alteração no runtime, nem diag6, shader flags,
split de CBs, flush extra, heaps ou extensão fictícia.
O fallback e o fence inexistente são **SUPPORTED por código**, não
exercitados como negativos específicos nesta rodada.

## Reprodução nativa e resultado

Compilados novamente `vk-stall-probe.c` (NDK, aarch64/API34) e
`tests/diag3/stall.comp` (glslang -V). Carga alvo 800 ms, abaixo do timeout
do kernel. Mesmo probe/shader/drivers em diretório novo; runner recusa
jogos e para no primeiro erro/timeout/mudança de qualquer contador GPU.

```sh
sh /data/local/tmp/quasar-rdr2-sync-ab-20261005-01/run-rdr2-sync-ab-device.sh ab1
```

[Exits / counters](raw-sync-ab/exits.txt): **9/9 PASS**, sem incremento
de GHG/GPF/GTO/GCF/GRH/GRF. Os sete casos ZERO validam conclusão/fences;
não fazem readback de conteúdo. Dois casos de dependência entre queues
fazem readback CPU: **wrong=0**, waits=VK_SUCCESS.

| Guard / controle | Tempo dentro do submit vazio | GPU completa em |
| --- | --- | --- |
| Samsung stock, uma execução | 0,12 ms | 794,33 ms |
| Diag1, três execuções | 787,16 / 789,70 / 791,00 ms | 787,70–791,55 ms |
| Diag2, três execuções | 0,17 / 0,32 / 0,19 ms | 790,18–792,19 ms |

Raw: [stock](raw-sync-ab/zero-stock.log),
[diag1](raw-sync-ab/zero-diag-1.log),
[diag2](raw-sync-ab/zero-avail-1.log),
[dependência/readback](raw-sync-ab/dependency-avail.log).
Não é medição de FPS nem demonstração de que uma GPU travada se recupera.

Regressão focada: [10/10 geometria PASS](geometry-smoke.log),
[outputs e counters](raw-geometry/exits.txt). Não reexecutamos as 220 cenas
com esse candidato; o 220/220 geom2 anterior não é um resultado do diag2.
[Host](host-tests.log): 76 testes focados PASS; não equivale à suite completa.
[Replay](replay-rdr2-diag2.json): produção 25 + addon 3 / 117 arquivos PASS.

## Entrega e limite

[Guia](../../../../packages/quasar940-adrenotools/rdr2-diag2/README.md).
`AMD_RADV_Quasar_v0.2.5_rdr2_diag2.zip`, 4.411.655 bytes, três entradas
na raiz; SHA do SO interno igual ao arquivo empacotado:
`aa6dd2502749370201d59fee5d9dbd7574c23ee3c2a19c17e9bebab8e5e851c1`.
ZIP em Downloads PC e `/sdcard/Download`, sem instalação automática.
SO geom2 conhecido preservado; candidato não substitui produção.

O usuário executou o teste do candidato. Maps confirmam diag2 no PID 22320;
coleta privada em `quasar/build-rdr2-live-diag2-20261005-01/`.
Baseline imediatamente antes do coletor: GHG=3, GPF=1, GTO=2, demais zero.
A abertura começou antes do coletor; arquivo por processo complementa
esse início. **Resultado GPU: FAIL.** O usuário não observou a janela
ERR_GFX_STATE nessa tentativa, mas relatou ciclos de 1–0 FPS e recuperação
brevíssima. Isso não é resolução do hang.

[Resumo por PID](progress-22320.json): GTO 2→45 no snapshot, GPF 1→2,
`FAILURE_OBSERVED`, `stability_pass=0`. Intervalo mediano de ~6,02 s entre
incrementos de GTO (43 incrementos observados nessa janela). Capturas
posteriores ainda privadas registram mais ciclos. O último snapshot após
o usuário encerrar o jogo tem GHG=120, GPF=2, GTO=118.
O guard de materialização não teve timeout; sua correção não basta para
resolver a GPU. **REFUTED:** materialização como solução completa do hang.
Ausência da janela não prova estabilidade nem sucesso dos jobs abortados.

[Trecho sanitizado](game-fault-excerpt-sanitized.log) e
[manifest privado](private-game-manifest.json) preservam um indício adicional:
BO 1221/kms 1079, VA `0xffff80010fd4c000`, preâmbulo IB de 96 B, destruído
com CS 9167 pendente. Depois foi reportado fault em `0x80010fd4c000`:
mesmo endereço nos 48 bits baixos. A mensagem `no_tracked_bo` do recorder
não prova endereço desconhecido: sua busca não normaliza essa diferença
de representação. O BO já estava destruído no instante da consulta.
CS 9166/9167 tiveram WAIT_CS=-125 no snapshot.

Esse evento ocorre **depois dos primeiros timeouts**. Destruição prematura
é hipótese **SUPPORTED** para essa falha posterior, não causa inicial
comprovada. O crescimento de scratch/rings recria preâmbulos e destrói os
anteriores no código; o winsys solicita UNMAP de VA imediatamente. A
[revisão estática do SGPU](kernel-lifetime-review.md) encontrou que o caminho
de submit libera reservas sem anexar seu fence aos BOs. Portanto, a rotina
de UNMAP que consulta essas reservas não oferece a garantia herdada do
AMDGPU. Isso reforça a hipótese de lifetime; não identifica o primeiro hang.
Não classificar todos os `destroy_pending` como use-after-free: só o
evento referenciado e sua ordem são relevantes.

Reproducer preparado: modo `grow` do `vk-stall-probe`, shader
`scratch-growth.comp`, mesma fila e dependência explícita. Objetivo:
crescer scratch/preâmbulo enquanto o dispatch anterior termina, com
readback CPU e guards de contadores. **Compilado; tentativa de execução
INCOMPLETE:** ADB desconectou, shell retornou 255 e não entregou resultado.
O usuário relatou reboot/travamento. Após reconexão, uptime=170,54 s às
12:16:18 e novos contadores zerados confirmam reboot; bootreason reporta
`reboot`, sem causa específica. O diretório da tentativa não foi encontrado
no aparelho. Pstore/last_kmsg negam acesso ao shell, e crash log pós-boot está
vazio. Não há prova de que o dispatch `grow` chegou a executar, nem de que
ele causou o reboot. Outputs privados em
`quasar/build-rdr2-lifetime-20261005-01/`; resultado GPU **INCOMPLETE**.
**Teste suspenso**, sem repetição: o modo `grow` agora retorna SKIP antes de
carregar o ICD. Não chamar um teste que não troca preâmbulo de confirmação.

Inspeção posterior sem executar shader: modo `compile` e captura com CS
bloqueado, documentados na [revisão](kernel-lifetime-review.md).
Confirmou scratch real (2048 B/thread) em Samsung e Quasar. Nenhum inicializa
a base no shader compilado. O preâmbulo Quasar capturado ainda escreve
USER_DATA_0/1 e TMPRING_SIZE, sem DISPATCH_SCRATCH_BASE. **SUPPORTED:** fronteira
de ABI/configuração a investigar; não é causa do RDR2 comprovada.
A captura Samsung parou no submit interno de inicialização gráfica, antes
do dispatch/scratch do probe; não serve para comparar sua base de scratch.
Nenhum fix de driver novo implementado ou promovido nesta inspeção.
