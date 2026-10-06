# RDR2 pior e crash após troca de configurações — 2026-10-06 13:37

Leitura somente de logs/prefs via ADB; nada foi alterado. Backup do container original antes das trocas:
`quasar/build-fex-tune-20261006-01/container-original.json` (e `.container.bak-20261006` no app).

## Crash às 13:37:29 (PROVEN)
`java.lang.OutOfMemoryError: Failed to allocate a 184 byte allocation … target footprint 268435456`
em `pool-15-thread-1` (`AbstractStringBuilder` / `Arrays.copyOf`) no processo `com.ludashi.benchmark`.
É o **heap Java do app (teto de 256 MB)**, não swap nem RAM do sistema (MemAvailable 7,8 GB, sem LMK).
Causa: o app acumula/escreve a saída do Wine; `shared_prefs` tem
`enable_wine_debug=true`, `wine_debug_channels="warn,err,fixme,vulkan"`. O canal **`vulkan`** liga `trace:vulkan`
em cada chamada: log de **1.940.990 linhas / 166 MB em ~6 min (~5.200 linhas/s)** (1,0 M `vkAllocateDescriptorSets`,
76 k `vkCreateBuffer`, 48 k `vkCreateImage`…). Isso também custa CPU/IO e derruba o FPS.

## Reboot às ~13:20
`sys.boot.reason = reboot,rampluschanged`: o RAM Plus foi alterado e o aparelho reiniciou. `SwapTotal` agora
**4 GB** (era ~16 GB ontem). Com 4 GB o processo do jogo volta ao regime do lt2 (swap cheio, ~2 GB do RDR2 em swap).

## O que mudou no container (diff vs original)
| Item | Antes | Agora |
| --- | --- | --- |
| Driver | astc1/geom8 | **`Quasar 940 v0.2.5-rdr2-lt2` (diagnóstico: recorder + marcadores)** |
| Wine | Proton-10.0-4-arm64ec-2 | Proton-11.0-2-arm64ec-1 |
| FEXCore | 2601, preset COMPATIBILITY | **2609-0, preset PERFORMANCE** |
| DXVK / VKD3D | 2.7.1-gplasync-0, async=0 / sem | gplasync-1, **async=1**, vkd3d-proton-3.0a |
| BCn do Wrapper | software, sem cache | **compute, cache=1** |
| Áudio | alsa | pulseaudio |
| Env | `DXVK_HUD=…fps…` | `RENDERER_SWAPCHAIN=0`, `DXVK_HUD=devinfo,version,api`, `DXVK_LOG_LEVEL=info` |
| Wine debug | warn,err,fixme | warn,err,fixme,**vulkan** |

Muitas variáveis juntas: **não é possível atribuir o FPS pior a uma só**. Os três candidatos mais fortes por
custo conhecido: (1) trace:vulkan a ~5.200 linhas/s; (2) driver de diagnóstico lt2 em vez de geom8/astc1;
(3) RAM Plus de 4 GB. FEX 2609/PERFORMANCE e Proton 11 são ganhos potenciais ainda **não medidos isoladamente**.

## Atualização 13:50 — nova medição com Wine debug desligado, FEX 2609/PERFORMANCE, RAM Plus 16 GB

Estado confirmado do processo (`/proc/<pid>/environ`): `WINEDEBUG=-all`, `FEX_TSOENABLED=0`, `VECTORTSO=0`,
`HALFBARRIERTSO=0`, `X87REDUCEDPRECISION=1`, `MULTIBLOCK=1`, `WRAPPER_VMEM_MAX_SIZE=4096` (o 12288 foi revertido),
`SwapTotal` 16 GB de novo. Medição `m1-fex2609-perf-nodebug` (100 s, após 60 s, RDR2 em jogo; privada em
`quasar/build-fex-tune-20261006-01/`). **FPS não medido** (o `dumpsys SurfaceFlinger --latency` não devolve quadros
para a camada BLAST do Winlator; usar o HUD do app como referência).

| Medida | Resultado |
| --- | --- |
| GPU | `gpu_busy` médio 49% (0% do tempo ≥ 90%); **clock = 252 MHz (mínimo) em 96% das amostras**; teto `gpu_max_clock` 252 MHz em 68 de 77 amostras, 315 em 8, 450 em 1 |
| CPU | threads principais 45%/28%/14% de um núcleo; clock de `cpu0/4/7/9` quase sempre 0,7–1,7 GHz (prime chega a 3,2 GHz) |
| Pedidos do Samsung GOS (HYPER-HAL, 110/235 pedidos) | GPU: 65% ≤ 400 MHz (252 MHz ×32); CPU: 48% ≤ 1,73 GHz (1,15–1,54 GHz ×77). **Mais restritivo que ontem** (então 74% ≤ 800 MHz GPU e ≤ 2,1 GHz CPU) |
| Instante da leitura | `scaling_max_freq` = **1,536 GHz em todos os núcleos** (HW: 1,96 / 2,59 / 3,21 GHz) |
| Bateria / energia | 34%, **no USB mas descarregando** (`current_avg` −0,2 a −2,4 A durante o jogo); temperatura 37–39 °C; `low_power=0`, **`adaptive_power_saving=1`** |
| Memória | RSS 2,3 GB, swap do processo 0,2 GB, swap total 16 GB |

**Leitura:** o hardware "sobra" porque o Samsung GOS mantém **CPU e GPU em clocks baixos** (GPU no mínimo 252 MHz,
CPU a 1,2–1,7 GHz) com o aparelho frio. Provável realimentação: a thread principal espera 47% em futex (outra thread),
o GOS vê pouca carga/ganho e baixa os tetos, o que alonga a cadeia e piora o FPS. **LIKELY, não isolado.**
Ações de sistema (desativar o GOS, travar clock, perfil de desempenho) são alterações de sistema; **não executadas**.
