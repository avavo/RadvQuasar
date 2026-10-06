# RDR2 geom8 vs perf1 — logs do benchmark, erro do perf1 e FPS baixo comum a todas as versões (SM-S926B, 2026-10-05)

Revisão **somente de logs já capturados**. O aparelho estava **desconectado**; nenhum comando foi
enviado a ele, nenhum arquivo existente (além de uma linha de índice em `docs/investigations/README.md`)
foi alterado, nenhuma build tocada. Outro agente trabalhava em paralelo em
`quasar/build-bcn-0030-20261005-01/`.

Rótulos: **PROVEN** (medido/registrado diretamente), **SUPPORTED** (evidência convergente, sem isolar),
**LIKELY**, **OPEN**, **NOT TESTED**.

## 0. Correções do usuário incorporadas (revisão 2)

1. **BCn não funciona ainda** (BC4–BC7): não entra como candidato de FPS. Retirado.
2. **O FPS é igual e baixo em todas as versões** (geom7, geom8, perf1…). Logo a causa dominante **não pode
   estar no que muda entre elas**. Rebaixados: guard de materialização, dreno por draw (o perf1 tem
   menos esperas e não ganhou FPS) e BCn. Fica a procura de fatores **comuns**.
3. **O geom8 foi encerrado pelo usuário, sem erros.** O SIGSEGV das 18:43 é a saída do app (§3), não
   uma falha do driver nem do jogo.
4. **O perf1 não foi encerrado pelo usuário**: terminou no erro gráfico do jogo (§4).

## 1. Fontes

| Fonte (privada, ignorada pelo Git) | Conteúdo útil |
| --- | --- |
| `quasar/build-perf1-crash-20261005-01/launcher_2026-10-05_18-32-59.txt` (137.093 linhas) | Wine/DXVK/Mesa da execução **geom8** |
| idem `..._18-45-23.txt` (121.741 linhas) | Execução **perf1** |
| idem `launcher-all/` (138 arquivos) | Histórico de todos os launchers; 19 logs com RDR2 desde 10-04 22:20 |
| idem `perf1-logcat.log`, `gpu-current.log` | `logcat -b all` e contadores/`meminfo` às 20:42. **Buffers `events`/`system`/`main` começam às 20:14/20:18/20:24: a janela dos benchmarks (18:32–~19:00) foi sobrescrita.** |
| `quasar/build-rdr2-geom7-20261005-01/logcat-all.txt` (338.708 linhas, 16:30–17:06) | **Logcat completo de uma sessão RDR2 real** (geom7), com temperatura, clocks e decisões do Game Optimizing Service. É a única fonte com dados de frequência/térmico durante o jogo |
| `quasar/build-rdr2-lt2-20261005-01/quasar-rdr2-lt2-20867-final.log` | Recorder do lt2: 1 amostra/s de ring, memória, BOs, sync (16:27–16:37, antes do RAM Plus de 16 GB) |

Hashes em [`private-manifest.json`](private-manifest.json). Trecho versionado:
[excerto sanitizado do SIGSEGV](crash-audio-sigsegv-sanitized.log). Os logs completos têm dados de
outros apps; não foram copiados.

**Limite estrutural:** o log do Wine não tem timestamp; para geom8/perf1 não há FPS, frametime, clock
nem temperatura. O que se sabe de clocks/térmico vem da sessão **geom7** (mesmo jogo, mesmo aparelho,
mesmo launcher), que serve de proxy para o ambiente, não de medição de geom8/perf1.

## 2. Identificação das duas execuções (PROVEN)

Ambas: RDR2 Lite, Wine ARM64EC, driver `Quasar MAGELLAN Mesa 26.3.0-devel`, `driverID=samsung`,
`prefetch=0`, mesmo preâmbulo (1201/2408 PM4 dwords).

| | Execução 1 | Execução 2 |
| --- | --- | --- |
| Início | 18:32:59 | 18:45:23 |
| Linha do driver | `hang workaround mode=1` | **`hang workaround mode=2`** |
| Identidade | **geom8** | **perf1** |
| Fim | **Encerrada pelo usuário** (SIGSEGV de áudio na saída, 18:43:14, uptime 638 s) | **Erro do jogo + travamento do Wine**, sem encerramento do usuário |

O modo de espera é a única diferença de configuração registrada. n=1 por driver.

## 3. geom8: SIGSEGV na thread de áudio do app (stack PROVEN; gatilho OPEN)

`Fatal signal 11 … fault addr 0x737d2e2900 in tid 15875 (Thread-12), pid 13676 (dashi.benchmark)`,
leitura, `memcpy` em `libaaudio_internal` ← `ALSAClient.writeDataToStream` (servidor de áudio do Winlator
embutido no Ludashi) ([excerto](crash-audio-sigsegv-sanitized.log)). Nenhum frame de Vulkan/Mesa/sgpu.

- **OPEN:** pode ser teardown do app: a thread do servidor ALSA ainda
  escreve num endereço inválido. Corrida de lifetime no launcher é uma hipótese; vem junto dos
  8 `X connection to :0 broken` / `XIO fatal` no fim do log do Wine. O stack não
  aponta diretamente para Quasar; não prova ausência de falha anterior GPU/jogo.
- A falha de áudio do launcher foi capturada; independência do driver e do FPS não foi isolada.
  Chiado de áudio relatado durante o jogo **não** está explicado por isso.
- **geom8 = 638 s sem nenhum erro nos logs** (sem `err:`/Vulkan, contadores SGPU zerados).

## 4. perf1: o erro gráfico do jogo

### 4.1 Evidência

1. **Assinatura idêntica à dos `ERR_GFX_STATE` anteriores (PROVEN no log).** O fim do log do perf1 tem:
   diálogo modal (`oleacc … L"#32770"` + `L"Button"`, thread `0134`) seguido de
   `RtlpWaitForCriticalSection section 00000001457A8E30 … blocked by 01e4`. Nos 19 logs com RDR2 do
   histórico, **a seção `1457A8E30` aparece em 10-04 22:20 e 10-05 11:34, 14:11, 15:00 e 15:42** (runs que
   terminaram em erro gráfico; o diálogo está no fim de quatro deles) e agora no perf1. O geom7 de 16:52
   (encerrado normalmente) e o run de 11:28 usam **outra** seção (`14579C198`), sem diálogo; o geom8 não tem
   nenhum dos dois. (Associação dos runs antigos ao `ERR_GFX_STATE` vem das notas do projeto, não de cada log.)
   Interpretação: a thread principal (`01e4`) mostra o `MessageBox` de erro do jogo segurando a seção
   enquanto outra thread (`0200`) espera. O **texto** do diálogo não é registrado; a ligação com
   `ERR_GFX_STATE` vem do relato do usuário e da identidade da assinatura.
2. **Os erros anteriores incrementavam contadores SGPU** (GTO 1→2 no diag1; GHG/GTO nos hangs de
   geom2–geom5). **Neste perf1 todos os seis contadores estão em 0** às 20:42, com o aparelho ligado
   desde ~17:10 (cobre as duas execuções). **PROVEN:** o kernel SGPU não registrou hang, timeout, page
   fault, reset nem falha de contexto. É a diferença mais importante entre este erro e os de
   geom2–geom5.
3. Nenhum erro Vulkan/DXVK/Mesa no log do Wine (o RDR2 usa Vulkan nativo, sem DXVK; o driver está com
   logging de produção desligado, então a ausência não é prova de que nada falhou).
4. Sem crash, tombstone ou ANR do jogo/launcher na execução perf1.

### 4.2 Hipóteses

| # | Hipótese | Estado | Para / contra |
| --- | --- | --- | --- |
| 1 | **Condição de corrida que o dreno por draw escondia** (único diferencial de configuração: modo 2 não drena após cada draw). Falha chegaria ao jogo (device lost lógico, estado inválido de GPU/sync) sem passar pelos contadores | **LIKELY / OPEN** | A assinatura volta justamente na primeira build "pós-0029" com menos esperas. Contra: contadores zerados; as sondas de 256 draws e geometria passaram em modo 2 |
| 2 | Falha de recurso (memória/alocação) vista pelo jogo | **OPEN** | Contadores zerados são compatíveis; sem log de memória da janela do erro |
| 3 | Fechamento da superfície/Wrapper (app em segundo plano, rotação, troca de app) gerando erro de apresentação | **OPEN** | Nada nos logs desse horário; o usuário sabe se mexeu no aparelho |
| 4 | Variação de cena (n=1) | **OPEN** | Sem repetição |

**Nenhuma é causa provada.** Estabilidade do modo 2 no RDR2: **NOT PROVEN**. Como a assinatura reaparece e
o dreno por draw é a única variável documentada, **não promover perf1**; manter geom8/modo 1 como padrão.

### 4.2b Revisão do código (2026-10-06): o perf1 rodou sem nenhuma proteção (PROVEN no código)

O modo 2 do 0023 (escrito em 03/10) tira o dreno VS/PS/CS após cada draw e, em troca, marca
`RADV_CMD_FLAG_XCLIPSE_DRAIN_BEFORE_TS` para drenar antes de cada flush CB/DB
(`radv_cmd_buffer.c`, `radv_xclipse_hang_wa`). Esse flag só é consumido no ramo antigo
`RELEASE_MEM` + `WAIT_REG_MEM` de `gfx10_cs_emit_cache_flush` (`radv_cs.c`).

O 0027 (05/10) passou o 940 para o handshake PWS, ligado por padrão. O log do perf1 confirma
`PWS flush=1`. Com PWS, o flush CB/DB vai pelo ramo `else if (flush_bits & RADV_CMD_FLAG_XCLIPSE_PWS)`,
que **ignora** o `XCLIPSE_DRAIN_BEFORE_TS`. Resultado:

| Build | Dreno após cada draw | Dreno antes do flush CB/DB |
| --- | --- | --- |
| geom8 (modo 1) | sim | não precisa |
| **perf1 (modo 2 + PWS)** | **não** | **não: o flag é descartado** |

O perf1 era, na prática, o modo 0 ("off, reproduz o hang") com PWS, e não a variante "mais barata, ainda
protegida" descrita nos resultados de desempenho. É também por isso que a sonda mostrou ~65% de ganho:
ela media a ausência total de drenos.

O que segue em aberto: os contadores SGPU zerados e o guard de materialização, que tem timeout de 5 s
igual ao do kernel, indicam que **não houve GPU travada ≥5 s**. A hipótese 1 acima passa a ser a mais
forte. Sem nenhum dreno, draws e dispatches se sobrepõem de um jeito que o 940 nunca rodou em jogo, e
alguma dependência que o driver não sincroniza explicitamente (escrita de shader lida pelo CP: queries,
contadores de streamout/NGG em memória do 0025, args indiretos) produz estado inválido que o jogo
reporta como `ERR_GFX_STATE`. O ponto exato continua **OPEN**.

Correção possível (não feita): fazer o modo 2 drenar também no ramo PWS. Isso seria o "modo 2" que
se pretendia testar, ainda não validado.

### 4.3 O que decide (captura que faltou)

Repetir o perf1 (e um geom8 de controle) com logcat contínuo em arquivo
(`adb logcat -v threadtime > arquivo`, ou `adb logcat -G 256M`), horário anotado e, **antes de fechar o
jogo** após o erro: `cat /sys/kernel/gpu/gpu_info`, `/proc/meminfo`, `VmRSS/VmSwap` do `RDR2.exe` e
captura da tela do modal (texto exato). Opcional: `debug.radv_xclipse_log=1` e, com root, ler
`/proc/<pid>/task/*/stack` das threads do jogo para ver onde a principal está presa.

## 5. FPS baixo comum a todas as versões: o que os logs sustentam

### 5.1 O que não foi isolado

- **BCn:** o usuário não percebeu diferença visual/FPS entre geom8 e lt2.
  Isso não mede o custo de upload ou memória nem prova que o Wrapper encaminhou
  BC4–BC7 ao decoder interno; ambos continuam candidatos a medir.
- **Dreno por draw (0023) e guard de materialização antigo:** o relato geom8≈lt2
  não isola os efeitos; o perf1 falhou e não há FPS comparável registrado.
  Não se pode descartá-los como fator dominante. Permanecem custos
  reais medidos nas sondas, mas sua ordem relativa ao custo total do frame não foi medida.
  (Em lt2 as esperas somaram só 0,424 s em ~1.036 s e os zero-submits 6,9 s, ≈0,7%.)

### 5.2 Achados novos (todos comuns a qualquer versão do driver)

**A. Estado do sistema durante o jogo, geom7, 16:52–17:06 (`logcat-all.txt`)**

| Item | Medido | Leitura |
| --- | --- | --- |
| **Samsung Game Optimizing Service (`com.samsung.android.game.gos`)** trata o Ludashi como jogo e emite, a cada ~1 s, `GPUMaxFreq`, `CPUMaxFreq` e `USER_TARGET_FPS` (HYPER-HAL: 456/368/153 pedidos no log) | PROVEN que existem e variam | O teto é **dinâmico** |
| Teto de GPU pedido, 17:00–17:06 (258 pedidos) | 252 MHz ×8, 315 ×5, 350 ×4, 400 ×4, 450 ×7, 500 ×26, 600 ×18, 700 ×46, **800 ×73**, 900 ×60, 1000 ×7; **74% ≤ 800 MHz**; o hardware chega a 1095 MHz (pedido de 1095000 visto às 17:06:49 pelo SIOP) | SUPPORTED: a GPU raramente é autorizada a ir ao máximo |
| Teto de CPU pedido, 16:56–17:06 (193 pedidos) | 768 MHz ×1, 864 ×5, 960 ×8, 1152 ×15, 1344 ×15, 1536 ×18, 1728 ×26, **2112 ×55**, 2496 ×32, 2880 ×18; **74% ≤ 2112 MHz**; nenhum ≥ 3 GHz, enquanto o cluster grande reporta teto de HW de 3,207 GHz | SUPPORTED: tetos bem abaixo do máximo num jogo que costuma ser limitado por CPU |
| **Clock real da GPU** (`SDHMS:LOAD LoadsFreqs`, últimos 3 campos = atual:máx:mín MHz, a cada 10 s) | 17:02–17:06: 252–402 MHz (ex.: 305, 308, 286, 305, 402, 380), chegando a 771–794 MHz só em picos curtos (16:57, 17:00) | GPU quase sempre em 25–40% do clock máximo |
| Temperatura (`SDHMS SIOP`, décimos de °C) | AP 58–69 °C no período (pico 68,9 às 16:58; 66,5 às 17:06); pele ≤ 46,5 °C; bateria ≤ 44,8 °C. **Aparelho no USB carregando** (`mPlugType:2`) | Quente, sem pedido térmico de teto de GPU (SIOP só aparece às 17:06:36, no fim) |
| Modo economia de bateria (PSM) | Ligado manualmente 16:37:40–16:49:23; **desligado** durante 16:52–17:06 | Não afeta a janela do geom7; estado em 18:32–19:00 **desconhecido** (buffer perdido) |
| Frame rate do app imposto pelo Game Mode | `renderFrameRate` com override **48 Hz** para o uid do Ludashi; GOS registra `48 fps not found in perfTable` (29×) | Não é limite ativo a 10–20 FPS; lookup falho do GOS é anomalia a observar |

**Importante:** é causa/efeito indeterminado. O GOS e os governors **baixam** o teto quando veem
pouca carga; um jogo preso em espera de CPU/sync recebe teto baixo e fica pior. Isso é coerente com B.
Só um A/B com clocks travados diferencia (§5.4).

**B. A GPU está ociosa boa parte do tempo (lt2 recorder, 1 amostra/s, 1.035 amostras)**

- `inflight` do ring de submit: **0 em 33%**, 1 em 47%, ≥2 em 20% das amostras; idade do CS mais antigo
  pendente < 10 ms em 60%, 10–20 ms em 16%, > 50 ms em ~4%. Com o diagnóstico ligado (custo extra).
- Taxa de submits: 28–48/s típica (média 49; picos de ~87/s em carga).
- **SUPPORTED:** quando a GPU está sendo o gargalo, a fila do ring fica cheia e as idades sobem. Aqui a
  fila está vazia ou com um item na maior parte do tempo: a GPU **espera trabalho**. O limite de FPS
  pode estar **antes** da GPU (CPU ou espera de sincronização no lado do jogo/Wine).
  O snapshot por segundo perde bursts e não fecha sozinho o gargalo.
- Combinando com A: GPU a ~300–400 MHz com teto de 700–800 e fila vazia = GPU subcarregada.
- A resolução de renderização é pequena (swapchain de 4 AHBs de ~3,7 MB ≈ 1280×720 RGBA8; janela
  1040×480 na tela). Em 720p, a falta de FPS dificilmente é de preenchimento de GPU.

**C. Pressão de memória do processo do jogo (lt2, época dos 4 GB de swap)**

- RSS do `RDR2.exe` caiu de 3,0 GB (t≈270 s) para ~1,4 GB e `VmSwap` chegou a **2,2–2,3 GB**, com
  `swapfree ≈ 0 MB` de t≈360 s em diante e `MemAvailable` ≈ 1,0–1,3 GB. BOs da GPU: 4,17–4,37 GB
  populados e fixos. 91 threads.
- **SUPPORTED:** ~60% da memória de CPU do jogo estava no swap com swap cheio → page faults na thread do jogo.
  O RAM Plus passou a 16 GB depois; o perfil atual do geom8/perf1 é **OPEN** (às 20:42, com o jogo fechado,
  `MemFree` 1,4 GB e zram em uso). O heap Vulkan anunciado é de 8 GiB (stock Samsung também anuncia 8 GiB;
  orçamento 3,7–7,6 GiB conforme a RAM livre), então o jogo dimensiona o streaming por um valor maior que a RAM
  realmente disponível.

**D. CPU: RDR2 roda emulado (Wine ARM64EC "experimental")**

- Nenhum perfil de CPU existe nos logs. O jogo é tipicamente limitado por CPU; com tetos de 2,1–2,5 GHz
  pedidos pelo GOS (A) e GPU ociosa (B), **CPU/emulação é a hipótese principal de ser comum a todas as
  versões**. **LIKELY, OPEN** até haver amostragem por thread (§5.4).

**E. Ruído do Wine (baixo):** `NtUserActivateKeyboardLayout` ≈ 98 chamadas/s (62.765 e 55.179 por execução),
mais `LdrLockLoaderLock` ~10 mil, na thread `01e4`/`0230`; arquivo de log de ~10 MB. Custo pequeno, mas
indica chamada em laço pelo jogo/Winlator. **LOW / NOT TESTED**; `WINEDEBUG=-all` elimina a escrita.

### 5.3 Ranking de causas do FPS baixo comum

| # | Candidato | Evidência | Estado |
| --- | --- | --- | --- |
| 1 | **Limite de CPU (emulação ARM64EC da lógica do jogo)**, agravado por tetos de CPU 2,1–2,5 GHz do GOS | GPU com fila vazia (B), GPU em 25–40% do clock (A), jogo conhecido por CPU-bound, CPU nunca recebe teto ≥ 3 GHz | **LIKELY; precisa de amostragem por thread para fechar** |
| 2 | **Tetos dinâmicos do Samsung GOS (GPU 252–1000 MHz, CPU 768–2880 MHz)** | 450+ pedidos de teto no período; 74% dos pedidos ≤ 800 MHz (GPU) e ≤ 2,1 GHz (CPU) | **SUPPORTED existir; efeito no FPS OPEN (pode ser consequência do #1)** |
| 3 | **Espera de memória / swap** do processo do jogo | VmSwap 2,3 GB, swap cheio (lt2); perfil atual não medido | **SUPPORTED (lt2); atual OPEN** |
| 4 | Térmico (AP 58–69 °C, carregando no USB) | Sem pedido SIOP de teto de GPU durante o jogo | **OPEN, não confirmado como limite** |
| 5 | Ruído de log do Wine (≈98 chamadas/s de layout de teclado) | Contagens acima | **LOW** |
| — | Guard de materialização, dreno por draw, BCn | Microbenchmarks têm custo; comparação atual sem perfil isolado | **OPEN, não refutados** |

### 5.4 Como fechar (um fator de cada vez, aparelho conectado; root só se disponível)

1. **Amostragem por thread durante o jogo** (somente leitura): `top -H -b -n 1 -p <pid RDR2.exe>` repetido, ou
   deltas de `utime+stime` em `/proc/<pid>/task/*/stat` por 10 s. Uma thread perto de **100% de um core grande**
   = CPU-bound (fecha o #1). Ler também `/proc/<pid>/task/*/wchan` e `.../stack`: se a thread de render/presente
   aparece esperando no `sgpu`/futex, o gargalo é sincronização e não cálculo.
2. **Teste de resolução**: mesmo trecho em resolução muito menor. FPS inalterado ⇒ não é GPU.
3. **Tetos do GOS**: repetir o trecho com a otimização de jogos da Samsung neutralizada ou o Game Booster em
   desempenho máximo (mudança de configuração do sistema: decisão do usuário, não feita aqui) e comparar clocks
   (`SDHMS LoadsFreqs` no logcat) e FPS. Alternativa com root: travar CPU/GPU em máximo e medir.
4. **Memória**: `VmRSS/VmSwap`, `MemAvailable`, `SwapFree` a cada 5–10 s na sessão atual (RAM Plus 16 GB), para
   saber se o item 3 do ranking ainda vale.
5. **Térmico**: manter o log de temperaturas (já sai no logcat) e testar o aparelho sem carregar/frio.
6. Sempre **logcat contínuo em arquivo** (§4.3). Esta rodada perdeu a janela dos benchmarks por rotação do buffer.

## 6. Resumo

- **geom8:** 638 s; SIGSEGV está na thread de áudio do launcher. Teardown e
  gatilho da falha OPEN; não há chamada Vulkan falha registrada.
- **perf1:** terminou no erro gráfico do jogo com a **mesma assinatura dos `ERR_GFX_STATE` anteriores**, mas com
  **contadores SGPU zerados** (diferente dos anteriores). Causa OPEN; suspeita principal: o dreno por draw do
  modo 1 escondia uma corrida. **Não promover perf1.**
- **FPS baixo relatado em geom8≈lt2:** o relato não isola a causa. Registros históricos apontam a GPU
  **subutilizada** (fila de submit vazia na maioria do tempo, GPU a ~300–400 MHz de 1095, tetos do GOS) e um jogo
  que roda emulado em CPU; memória do processo também pesou (lt2). **Hipótese: gargalo de CPU /
  espera fora da GPU**, a confirmar com amostragem por thread. Nada disso é medição de FPS no geom8/perf1.
