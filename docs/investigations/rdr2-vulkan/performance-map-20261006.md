# RDR2 no Xclipse 940 — mapa de desempenho e otimizações (2026-10-06)

Objetivo do usuário: desempenho agora, melhor tradução do FEX, uso real do hardware que sobra, e código
de shader mais "mastigado" para as Xclipse. BCn fica como está (não atrapalha). Este documento junta o
que os logs salvos mostram, o que foi **implementado** nesta rodada e o que falta, por prioridade.
Nada aqui foi testado no aparelho nesta rodada (o usuário pediu trabalho de engenharia, não teste).

## 1. Onde o tempo vai (evidência já registrada)

| Medida | Valor | Fonte |
| --- | --- | --- |
| GPU | 32–49% ocupada em média, **no clock mínimo (252 de 1095 MHz) em 70–96% das amostras** | [astc1 ao vivo](../../../data/devices/SM-S926B/2026-10-05-astc-device-32/live-rdr2-astc1-session.md), [m1](../../../data/devices/SM-S926B/2026-10-06-rdr2-config-regression-33/RESULTS.md) |
| CPU | 57% dos 10 núcleos ociosos; núcleos a 0,7–1,7 GHz a maior parte do tempo | idem |
| Thread principal | 50% rodando, **47% em `futex_wait_queue`** esperando outras threads do jogo; nunca esperando fence do sgpu | idem |
| Workers | espalhados igualmente em cpu0–3 (A520 1,96 GHz, in-order) e nos grandes | idem |
| Samsung GOS | pede teto de GPU de 252–800 MHz e de CPU de 1,15–2,1 GHz em ~70% dos pedidos | logcat geom7 e 2026-10-06 |
| Driver/winsys | esperas de materialização 0,4 s e zero-submits 6,9 s em ~18 min (≈0,7%) **no lt2, que usava o guard `WAIT_AVAILABLE`**. Nas builds de produção o guard esperava a GPU terminar o quadro; custo não medido, corrigido no 0034 | lt2, revisão de código |
| Memória | 4,38 GB de BOs estáveis (sem vazamento); com swap de 4 GB, 60% da RAM do jogo foi para swap | lt2 |

**Conclusão:** nenhum recurso está saturado. O jogo traduzido fica preso numa cadeia de dependências
entre threads, e o sistema reage baixando clocks porque vê pouca carga. O FPS igual em todas as versões
do driver confirma que o limite não é o código do driver nem os shaders, por enquanto.

## 2. Implementado nesta rodada

### 2.1 Driver: 0033 ADPF (perf2)

O driver informa ao Android o orçamento de quadro e as threads mais ocupadas do jogo, como um jogo nativo
faz. Ataca diretamente os clocks baixos e os workers nos núcleos pequenos, sem tocar em configuração do
sistema. [Patch e detalhes](../../../quasar/radv-integration/mesa-26.3-devel/adpf-hints-20261006/README.md) ·
[pacote perf2](../../../packages/quasar940-adrenotools/perf2/README.md). Compilado; não testado no aparelho.

Efeito colateral útil: o instrumento `RADV_XCLIPSE_PERF=1` (quadros, espera de GPU vs. código do
emulador, por thread, tag `RADV_PERF`) passa a contar quadros sob o Wrapper do Winlator. Antes só
funcionava no caminho Android nativo.

### 2.1b Driver: 0034, revisão do lado CPU (perf3)

[Revisão e correções](../../../quasar/radv-integration/mesa-26.3-devel/cpu-path-20261006/README.md).
O achado principal: em todo present do Wrapper, o driver esperava a GPU **terminar** o quadro antes de
exportar fences (guard de materialização com `WAIT_FOR_SUBMIT`). Agora espera só a fence **existir**, como
no lt2. Também tira a avaliação de argumentos de log em todo draw e duas fontes de disputa de cache entre
núcleos. Pacote [perf3](../../../packages/quasar940-adrenotools/perf3/README.md) = perf2 + 0034.
Compilado; não testado no aparelho.

### 2.1c Driver: 0035, revisão do lado GPU (perf4)

[Revisão e knobs](../../../quasar/radv-integration/mesa-26.3-devel/gpu-path-20261006/README.md). Os maiores
custos de GPU vêm do bring-up:

- dreno após cada draw (modo 1);
- flush e invalidação do cache de cor após **cada** draw, quando o stream Samsung de origem faz isso só
  após o clear;
- binning fixo de 128×128 para qualquer render target.

O 0035 mantém o padrão e acrescenta `RADV_XCLIPSE_CBFLUSH=meta|off`. Também corrige o modo 2 de espera,
que com PWS não drenava nada: era o defeito do perf1. Pacote [perf4](../../../packages/quasar940-adrenotools/perf4/README.md).

### 2.1d Driver: 0036, revisão do compilador de shader (perf5)

[Revisão](../../../quasar/radv-integration/mesa-26.3-devel/compiler-isa-20261006/README.md). O NIR do 940 escolhia
as instruções de ALU pelo nível do processador de comandos (GFX10.3), enquanto o ACO emite ISA GFX11.
Consequências:

- o produto escalar inteiro de 16 bits ia para um opcode que o GFX11 não tem, e o driver ainda anunciava
  esse caminho como acelerado;
- o produto de 8 bits de sinal misto, que o GFX11 tem, não era usado.

Ambos corrigidos. Também foram acrescentados:

- o knob `RADV_XCLIPSE_DELAY_ALU`: o `s_delay_alu` foi desligado sem evidência no 940;
- a retirada dos knobs de runtime da chave do cache de shader: um A/B não recompila mais tudo.

Pacote [perf5](../../../packages/quasar940-adrenotools/perf5/README.md).

### 2.1e Driver: 0037, revisão de memória (perf6)

[Revisão](../../../quasar/radv-integration/mesa-26.3-devel/memory-path-20261006/README.md).

- **Cache de shader:** ficava em `usr/tmp`, que o Winlator apaga a cada abertura (verificado no aparelho).
  Pipelines e shaders internos recompilavam em toda abertura. Agora vai para `$HOME/.cache`.
- **MEMGUARD:** a recusa de alocação acima de 8 GB pinados no sistema, que o RDR2 mostra como
  `ERR_GFX_STATE` sem contador de GPU, passa a aparecer no log.
- **Recomendação:** `maxDeviceMemory` ≤ 8192 no Wrapper.

Pacote [perf6](../../../packages/quasar940-adrenotools/perf6/README.md).

### 2.2 FEX: o que foi aplicado no container (Winlator vanilla, com backup)

- **FEX 2601 → 2609** (o 2609 já estava instalado no app; o container estava fixado no 2601, de janeiro).
  O que o 2609 traz para este caso, pelas notas oficiais:
  - menos contenção de lock no JIT quando várias threads traduzem ao mesmo tempo;
  - otimização no lookup do EC map do ARM64EC (2607);
  - instruções FIST sem TSO (2605);
  - correção de alocações do JIT parando no espaço de 32 bits (2607);
  - config por app funcionando no Win32: o commit "Actually set app config path and name" é de 31/07,
    então o 2601 ignorava AppConfig no Wine.
- **`FEX_DISKCACHE=1`**: o código x86 já traduzido vai para um banco em disco e é reaproveitado no próprio
  jogo e nas próximas aberturas. Isso reduz travadas do JIT e o tempo de carregamento. O RDR2 tem ~73 MB de
  código: `.text` de 53 MB, mais uma segunda `.text` de 20 MB, que parece de proteção.
  - Limites do 2609: o cache cresce sem teto e pode não invalidar entradas velhas se os arquivos mudarem.
    Fica em `%APPDATA%` do prefixo Wine; apagar se ocupar espaço demais.
- Antes, nesta mesma rodada: Wine debug desligado (era a causa do crash por falta de memória do app),
  `DXVK_LOG_LEVEL=none` e `RADV_XCLIPSE_PERF=1`.

Backups no aparelho: `.container.bak-20261006` e `.container.bak-20261006-fex` em
`files/imagefs/home/xuser/`, e `files/prefs.bak-20261006.xml`. No PC, ficam em
`quasar/build-fex-tune-20261006-01/vanilla-*.json|xml`.

### 2.3 Medição de ISA: `vk-alu-bench`

[`quasar/tools/vk-alu-bench.c`](../../../quasar/tools/vk-alu-bench.c) +
[`quasar/tests/graphics/alu/alu.frag`](../../../quasar/tests/graphics/alu/alu.frag). Mede custo por classe de
instrução, com o mesmo SPIR-V no Quasar e no driver Samsung (`system`). Cobre 26 variantes:

- float: add, mul, fma, fma com modificadores neg/abs (VOP3), med3, select/cndmask, cvt e dot4;
- transcendentais: rcp, rsq, sqrt, exp2, log2, sin e fdiv completo;
- inteiro: add, mul 32, mul 24 bits, div, shift/xor e bfe;
- int64: add e mul;
- f16 empacotado;
- latência (1 cadeia) de fma e rcp.

Cada classe roda logo depois de uma referência FADD, e `rel_fadd` sai como razão. Assim o resultado
sobrevive à troca de clock do DVFS/GOS. Compilado com NDK r29 e `-Werror`, com 27 SPIR-V em
`quasar/build-alu-bench-20261006/`. Ainda não executado.

```sh
# no aparelho, jogo fechado, um processo por vez:
./vk-alu-bench /data/local/tmp/<dir>/vulkan.quasar.so .   # Quasar (com RADV_DEBUG=shaders para ver o ISA)
./vk-alu-bench system .                                     # driver Samsung, mesmo SPIR-V
```

## 3. FEX: o que os logs e o binário mostram

- **As variáveis de ambiente do preset do Winlator sobrescrevem o AppConfig.** O FEX empilha
  global → app → `FEX_APP_CONFIG` → ambiente, e o ambiente vence (`Source/Common/Config.cpp`,
  `LoadConfig`). Por isso TSO e afins só mudam pelo preset ou pelas variáveis do container. O AppConfig
  serve para opções que o preset não define.
- **O RDR2.exe não tem Load Config** (`LoadConfigTableRVA = 0`, linker 14.16, build de 2024). Não há
  metadados voláteis, então `VolatileMetadata` não ajuda: o TSO vale para todo o código do jogo.
  - Com TSO ligado (COMPATIBILITY): toda carga e escrita vira acesso ordenado (LDAPR/STLR), seguro e caro.
  - Com TSO desligado (PERFORMANCE): rápido, mas sujeito a corrida entre threads. É compatível com o
    carregamento que travou em `futex` com o PERFORMANCE em 06/10. **Não provado.**
- **Caminho intermediário possível:** `Misc.ExtendedVolatileMetadata` (só WoW64/ARM64EC) aceita metadados
  voláteis fornecidos por configuração. Marcar faixas do RDR2.exe como não voláteis deixaria o TSO só onde
  importa. Exige saber quais faixas de código são seguras (profiling com `BlockJITNaming`). Não feito.
- Depois do 2609 o FEX já corrigiu números de syscall NT hardcoded no ARM64EC (29/09) e flags de contexto
  no `ThreadTerm` (28/09). Uma build 2610 ou uma compilada da main pode valer a pena quando sair.

## 4. ISA "mastigada" para as Xclipse: estado atual e plano

Estado do compilador para o 940 (série 0001–0032):

| Item | Hoje | Observação |
| --- | --- | --- |
| VOPD (dual-issue) | **desligado** (`has_vopd=false`, 0020) | emitir `v_dual_*` gerava timeout de GPU |
| `s_delay_alu` | **não emitido** (`no_delay_alu`, 0021) | — |
| Wave do PS e CS | 64 (padrão RADV) | wave32 em compute falhou em 4 casos de imagem/texel (P7.2): não trocar no escuro |
| Wave de geometria (NGG) | 32 (0025) | wave64 trava GS |
| Culling NGG por shader | desligado no 940 (0013) | — |

Com VOPD e `s_delay_alu` fora, o ACO já evita as formas mais complexas de emissão. O próximo passo é
medir antes de mudar regra: o `vk-alu-bench` responde quais classes são caras no 940 e onde o Quasar fica
atrás do driver Samsung no mesmo SPIR-V. Regras candidatas, cada uma só se a medida mostrar ganho:

1. multiplicação inteira de 32 bits → `v_mul_u32_u24` quando a análise de faixa do NIR prova 24 bits;
2. divisão inteira e fdiv completo → sequências mais curtas, quando a precisão permitir;
3. modificadores neg/abs em VOP3 → reescrever para VOP2 quando o modificador custar ciclo;
4. f16 empacotado → evitar pacotes se `v_pk_*` for mais lento que dois f32;
5. transcendentais → agendar as cadeias `rcp/rsq/exp` intercaladas com ALU simples (latência sem
   `s_delay_alu`).

Nada disso move o FPS enquanto a GPU estiver ociosa (seção 1). Passa a importar quando o ADPF e o FEX
liberarem a CPU e a GPU virar o limite, ainda mais com o GOS segurando ela a 252–800 MHz.

## 5. Recursos

- **Memória:** sem vazamento no driver; o conjunto de trabalho é de 4,38 GB. Com RAM Plus de 4 GB o jogo
  vai para swap; manter 16 GB. `maxDeviceMemory=12288` anuncia um heap maior que a RAM do aparelho:
  não recomendado.
- **Logs:** Wine debug com `+vulkan` gerava ~5.200 linhas/s e derrubou o app por falta de memória.
  Desligado. O HUD do DXVK não afeta o RDR2 (o jogo usa Vulkan nativo).
- **Núcleos:** o ADPF põe as threads ocupadas nos núcleos grandes. Restringir o `cpuList` a 4–9 continua
  como alternativa se o ADPF for recusado no processo Wine.

## 6. Próximos passos, por prioridade

1. Rodar o perf2 com o FEX 2609 + DiskCache e conferir no log a linha `radv: Xclipse ADPF on: ...` e o
   FPS (`RADV_XCLIPSE_PERF=1`, tag `RADV_PERF`).
2. A/B de TSO (preset COMPATIBILITY × PERFORMANCE) com o 2609, observando travamento no carregamento.
3. `vk-alu-bench` Quasar × Samsung e implementação das regras de ISA que a medida justificar.
4. Duração de GPU no ADPF (`reportActualWorkDuration2`, API 35), se a GPU virar o limite.
5. `ExtendedVolatileMetadata` para o RDR2.exe, se o TSO se mostrar o maior custo.
