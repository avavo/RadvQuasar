# RDR2 com o astc1 selecionado — sessão ao vivo, 2026-10-05 21:27–~21:38

Observação **somente leitura** via ADB com o jogo aberto (nenhuma propriedade, clock, afinidade ou
configuração foi alterada). Relato do usuário: ~15 FPS, texturas ainda erradas, depois o jogo travou.
Log privado: `quasar/build-astc-run-20261005-01/launcher_2026-10-05_21-27-57.txt`
(sha256 conferido no PC; 112.610 linhas; original em `/sdcard/Winlator/logs/`).

## Configuração real do processo (PROVEN, `/proc/<pid>/environ`)

- Driver: `adrenotools/Quasar 940 v0.2.5-astc1 experimental` com `hang workaround mode=1`, `prefetch=0`.
- **`WRAPPER_EMULATE_BCN=3`** e **nenhuma** `RADV_XCLIPSE_NATIVE_ASTC` / `RADV_XCLIPSE_BC_TRANSCODE_ASTC`.
  Logo o caminho ASTC do astc1 estava **desligado** e o BCn foi emulado pelo **Wrapper** (decoder
  conhecido como defeituoso em BC4–BC7). **As texturas erradas são o comportamento já conhecido da emulação do
  launcher, não resultado do ASTC nem do 0030/0031**: o ICD nem recebeu BC4–BC7.
- `WINEDEBUG=+warn,+err,+fixme` (≈100 linhas/s no log; 8,8–10,7 MB por sessão) e `DXVK_HUD=devinfo,fps,version,api`
  ligados; `WRAPPER_DISABLE_PRESENT_WAIT=0`, `MESA_VK_WSI_PRESENT_MODE=mailbox`.

## FPS ~15: medições (RDR2.exe, 90 threads)

| Medida | Resultado |
| --- | --- |
| CPU total do sistema | ~1000% disponível, **568% ocioso** (≈43% usado) |
| Thread principal/render (nice −19) | 64–67% de um core (média 66%); estado: **rodando 50%, `futex_wait_queue` 47%, `do_select` 3%** em 150 amostras; **nunca** em espera de fence/ioctl do sgpu |
| Onde roda | cpu9 (prime) 55%, cpu7/8 40% |
| Outras threads | `do_sys_poll`/`do_select` (esync), 14–28% cada; workers (nice +6) espalhados **uniformemente em cpu0–3 (A520, 1,96 GHz) e nos demais** |
| GPU, 60 amostras/15 s | `gpu_busy` médio **32%**, ≥90% em só 5% do tempo; **`gpu_clock` = 252 MHz (mínimo) em 70% das amostras**, média 413 MHz; tabela vai a 1095 MHz; teto `gpu_max_clock` ≤400 MHz em 55%, ≥900 MHz em 33% (Samsung GOS muda o teto 252↔800 MHz em dezenas de ms) |
| Temperatura GPU (`gpu_tmu`) | 65 °C; AP 55 °C, pele 40 °C |
| CPU cap | prime 2,69 de 3,21 GHz; demais 85–95% do máximo (térmico leve); GOS pedindo 2,88 GHz |
| Contadores SGPU | todos 0 |

Leitura: **nenhum recurso saturado** (GPU 32%, CPU 43%, nenhuma thread a 100%); a thread principal passa
~metade do tempo **esperando outra thread do jogo/Wine** (futex), não a GPU. Isso explica por que o FPS é igual
em todas as versões do driver: o limite está na cadeia de dependência entre threads do jogo emulado
(provável: tarefas de worker em núcleos pequenos/baixa prioridade; custo de emulação/sincronização). **LIKELY,
não provado**; as hipóteses de driver (guard, dreno, BCn, ASTC) não aparecem no estado de espera medido.

Correção a uma frase anterior: numa janela curta (12 amostras) vi GPU a 100% com teto baixo; sobre 60 amostras a
GPU está majoritariamente ociosa e no clock mínimo. Vale a medição maior.

## "Travou"

- Fim do log: duas mensagens `RtlpWaitForCriticalSection section 14579C198 … thread 01e4, blocked by 0204 (60 s)`
  = **a thread principal ficou ≥120 s bloqueada numa seção crítica mantida pela thread 0204**; sem diálogo modal.
  É **outra assinatura** que a do `ERR_GFX_STATE` (`1457A8E30` + diálogo). A mesma seção `14579C198` apareceu no
  geom7 de 16:52 e no run de 11:28.
- Contadores SGPU = 0, nenhum crash/ANR do app (buffer `crash` só tem o SIGSEGV de áudio de 18:43). Às 21:38 o
  processo já não existia (fechado pelo usuário/sistema); sem GPU suspensa (`gpu_busy=0`, `gpu_clock=0`).
- **Causa do travamento: OPEN.** O kernel SGPU não viu hang de GPU; é deadlock/espera de thread do jogo ou do Wine.
  Falta o estado das threads **durante** o travamento (`/proc/<pid>/task/*/wchan`, `stack`, `syscall`) para saber
  o que a 0204 estava esperando (se um ioctl do sgpu/driver ou um futex).

## Próximos passos (cada um muda uma coisa; pedir autorização antes)

1. No próximo travamento, **antes de fechar**: `for t in /proc/<pid>/task/*; do echo $t $(cat $t/comm) $(cat $t/wchan); done`
   (via `run-as com.ludashi.benchmark`) e `gpu_info`. Mostra onde está a 0204.
2. Container: `WINEDEBUG=-all` e sem `DXVK_HUD` (remove ruído de ~100 linhas/s).
3. Para testar BC no Quasar de fato: `WRAPPER_EMULATE_BCN=0` + (geom8: nada; astc1: `RADV_XCLIPSE_NATIVE_ASTC=1` e
   `RADV_XCLIPSE_BC_TRANSCODE_ASTC=1`). Mudança de configuração do container: decisão do usuário.
4. Afinidade/prioridade dos workers (root, temporário): exigir `su`; só com permissão.
