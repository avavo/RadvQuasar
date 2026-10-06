# 0033 — dicas ADPF do driver para o Android (frame budget + threads críticas)

Aplicar depois de 0001–0032 (base do pacote astc1). Mesa `e1f3f372` / `26.3.0-devel`.
**IMPLEMENTED / BUILT / NOT DEVICE-TESTED.** Pacote: [perf2](../../../../packages/quasar940-adrenotools/perf2/README.md).

**Revisão 06/10:** lifecycle/inicialização e escopo do ADPF exigiram o
[0038](../adpf-lifecycle-20261006/README.md), entregue no perf6-r1. O mock
passou no S926B; serviço real/clocks/FPS continuam NOT TESTED. O texto abaixo
descreve o 0033 original, não uma aprovação do pacote isolado.

## Problema que ataca (evidência já registrada)

Medições no S926B com RDR2 rodando ([sessão astc1](../../../../data/devices/SM-S926B/2026-10-05-astc-device-32/live-rdr2-astc1-session.md),
[regressão de config](../../../../data/devices/SM-S926B/2026-10-06-rdr2-config-regression-33/RESULTS.md)):

- GPU no clock mínimo (252 de 1095 MHz) em 70–96% das amostras; CPU a 1,15–1,7 GHz na maior parte do
  tempo, com 57% dos núcleos ociosos; o Samsung Game Optimizing Service baixa os tetos porque vê
  pouca carga.
- Thread principal do jogo: 50% rodando, 47% em `futex_wait_queue` esperando outras threads do jogo;
  as threads de trabalho caem também nos núcleos A520 (cpu0–3, 1,96 GHz).
- Nenhuma espera de fence/ioctl do sgpu nas amostras da thread principal:
  sugere CPU/sincronização, mas não exclui custos do driver em outra thread ou janela.

ADPF permite solicitar ajustes de desempenho ao SO; a aceitação e o efeito
dependem do serviço. O 0033 tenta informar o orçamento pelo ICD, sem ganho
de FPS comprovado nos pacotes perf.

## O que o patch faz

- `src/vulkan/runtime/vk_xclipse_adpf.{c,h}` (novo):
  - abre `libandroid.so` com `dlopen` (nada novo é linkado; `NEEDED` igual ao astc1) e resolve
    `APerformanceHint_getManager/createSession/reportActualWorkDuration/setThreads` e, se existir,
    `setPreferPowerEfficiency(false)`;
  - cria **uma sessão** com a thread que apresenta + as threads mais ocupadas do processo
    (até 8, ranqueadas por `utime+stime` de `/proc/self/task/*/stat`, mínimo 5% de um núcleo);
  - uma thread auxiliar (`quasar-adpf`, 64 KB de pilha) refaz a escolha a cada 1 s, fora do caminho de
    submit, e só chama `setThreads` quando o conjunto muda;
  - a cada quadro, reporta como duração real o intervalo entre quadros. Alvo padrão: 1/30 s.
    O SO decide clocks/posicionamento; não há garantia de núcleo grande.
    Intervalos menores que 2 ms (segunda fence do mesmo present) são
    ignorados, e maiores que 500 ms (carregamento/pausa) não são reportados;
  - qualquer falha (sem biblioteca, sem serviço, sessão recusada) desliga o recurso no processo e
    imprime **uma** linha `radv: Xclipse ADPF ...` no log do launcher (e no logcat, tag `RADV_ADPF`).
- `vk_queue.c` (`vk_common_QueueSubmit2`): marca de quadro sob WSI em camadas. O Wrapper do Winlator
  é o WSI do Mesa por cima deste ICD; `wsi_common_queue_present` sinaliza a fence de throttle do
  swapchain com um submit **sem command buffers**, uma vez por present. Submits do jogo sempre têm
  command buffers na assinatura observada; **a detecção é heurística**, pois
  submits vazios com fence também podem vir do app. O mesmo ponto alimenta o instrumento `RADV_XCLIPSE_PERF`, que antes só contava
  quadros no caminho Android nativo e sob o Wrapper mostrava 0 FPS.
- `radv_android.c`: mesma marca no `QueueSignalReleaseImageANDROID` (caminho Android nativo).

Knobs (env ou propriedade, lidos uma vez):

| Knob | Efeito |
| --- | --- |
| `RADV_XCLIPSE_ADPF=0` / `debug.radv_xclipse_adpf=0` | desliga (padrão ligado) |
| `RADV_XCLIPSE_ADPF_FPS=N` / `debug.radv_xclipse_adpf_fps=N` | orçamento em fps, 10–144, padrão 30 |

## O que não faz

- Não mexe em configurações do sistema, sysfs, GOS, governor ou clocks. Usa só a API pública do NDK que
  qualquer jogo nativo usa. Não ultrapassa tetos térmicos nem tetos do GOS.
- Não muda shaders, esperas (`hang_wa` continua modo 1), PWS, prefetch, BCn/ASTC ou memória.
- Não informa duração de GPU (`reportActualWorkDuration2`, API 35). Fica como próximo passo, se a
  GPU passar a ser o limite.

## Validação

- **PROVEN (host):** compila e linka com NDK r29/API 34 junto do restante (834/834), sem avisos nos
  arquivos novos; o patch aplica limpo sobre a base astc1 (0001–0032); símbolos `adpf_*` presentes;
  dependências dinâmicas iguais às do astc1 (`libandroid` só por `dlopen`).
- **NOT TESTED no aparelho**, a pedido do usuário: se o serviço aceita a sessão dentro do processo
  Wine, o efeito em clocks/posicionamento e o FPS.

Como verificar quando for rodar: o log do launcher deve ter `radv: Xclipse ADPF on: target 30 fps ...`
ou o motivo de estar indisponível. `RADV_XCLIPSE_PERF=1` passa a mostrar quadros sob o Wrapper.
