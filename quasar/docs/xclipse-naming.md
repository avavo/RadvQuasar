# Nomenclatura Xclipse do projeto Quasar

Atualizado em 2026-12-14. Nomes que o próprio projeto escolheu para os chips
Samsung Xclipse, distintos dos codinomes internos AMD/vendor quando eles
existem, e da string exibida em `deviceName` do Vulkan.

## Tabela

| Xclipse | Nome do projeto | Codinome vendor | `ac_xclipse_model` | Caminho de registrador | Estado |
| --- | --- | --- | --- | --- | --- |
| 920 | **Voyager** (exibe "VOYAGER (VANGOGH LITE)") | VOYAGER (MGFX0) | `AC_XCLIPSE_920` | próprio — sem regmap de contexto (não há dispositivo VIKING pra medir) | **PROVEN** no S926B/S22U — detectado, sem regmap |
| 530 | **Titan** | TITAN (MGFX1) | `AC_XCLIPSE_530` | próprio — `ac_titan_regmap.h`, gate `RADV_XCLIPSE_TITAN` | detecção existe (`s5e8845`); regmap nunca exercido em device real por este projeto |
| 940 | **Magellan** | MGFX2 | `AC_XCLIPSE_940` | reaproveita o de 530 via `RADV_XCLIPSE_MGFX2` — mesmos offsets, medido contra os headers do kernel vendor (`gc_10_4_0_offset_m1.h` vs `_m2.h`, 3740/3740) | **PROVEN** no S926B e no SM-S721B de um segundo aparelho — `fs_invocations=0` em ambos |
| 540 | **Ariel** | ARIEL (MGFX2_MID) | `AC_XCLIPSE_540` | MGFX2 e tabela de contexto 540 do JimVulkan | **renderização básica validada** no A56 — triângulo vermelho passou com cache de shaders ligado |
| 550 | **Triton** | — | `AC_XCLIPSE_550` | reaproveita o de 530 (agrupado como 5xx) | **reservado** — idem |
| 950 | **Galileo** | — | `AC_XCLIPSE_950` | reaproveita o de 940 (agrupado como 9xx) | **reservado** — idem |
| 960 | **Juno** | — | `AC_XCLIPSE_960` | reaproveita o de 940 (agrupado como 9xx) | **reservado** — idem |

## Regra de agrupamento

Nenhum chip novo ganha caminho de registrador próprio por padrão. O Quasar usa
o caminho MGFX2 para 940 e 540, conforme a referência do JimVulkan; os ajustes
de contexto capturados e medidos especificamente no 940 continuam exclusivos
dele. Xclipse 550, 950 e 960 continuam sem seleção no Quasar; o 530 mantém
o estado descrito na tabela.

## Evidência para o Xclipse 540

- O ADB identificou `SM-A566E` e `ro.soc.model=s5e8855`, com `sgpu` como
  driver DRM e acesso root. O código atual do JimVulkan associa `s5e8855` e
  `chip_rev 0x02300100` ao Exynos 1580 / Xclipse 540 / ARIEL, com 4 CU,
  1 SE × 1 SA e sem ray tracing de hardware:
  [JimVulkan/radv-xclipse](https://github.com/JimVulkan/radv-xclipse).
- O Quasar detecta o 540 pelo chip revision, usando `ro.soc.model` como
  fallback, classifica o core como GFX11, seleciona MGFX2 e anuncia o nome
  `Quasar Xclipse 540 ARIEL Mesa <versão>`.
- O ICD Quasar compilado para Android foi carregado diretamente pelo harness
  via ADB/root, sem substituir o driver do sistema. Em imagem linear RGBA8 de
  64×64, o triângulo vermelho produziu 1.152 pixels vermelhos, 2.944 pretos,
  zero pixels incorretos e zero violações de guarda. A primeira execução com
  cache habilitado e a repetição que reutilizou o shader passaram.
- A causa era a etapa NIR usar a máscara de canais e a flag `COMPR` GFX10.3
  apesar do core GFX11. O Quasar agora segue `gfx11_export_conventions` para
  exports de cor e MRTZ; a ABI de cache híbrida foi versionada para descartar
  shaders compilados pela convenção anterior.
- Este resultado valida a renderização básica no A56; não declara aprovação
  de CTS Vulkan ou compatibilidade ampla com jogos.
- [Relatório, logs, temperaturas e hashes da validação](xclipse-540-a56-validation-20261214.md).

## O que é exibido na tela vs. o que afeta o comportamento

- `deviceName` do Vulkan (o que aparece em apps) usa o número de modelo e o
  nome de `radv_xclipse_model_number()`/`radv_xclipse_display_name()` em
  `radv_physical_device.c`: `Quasar Xclipse 940 MAGELLAN Mesa 27.0.0-devel`
  ou `Quasar Xclipse 540 ARIEL Mesa 27.0.0-devel`. É **puramente textual** e
  não influencia decisões de codegen ou registrador.
- `info->family` (o enum `CHIP_VANGOGH`/`CHIP_TITAN`/`CHIP_MAGELLAN`)
  **influencia de verdade**: decide `ac_get_gfx_level()` por posição
  ordinal no enum, e alimenta checagens tipo `family >= CHIP_NAVI23` em
  vários pontos do driver. Por isso a detecção do 940 mantém
  `family == CHIP_VANGOGH` de propósito, em vez de virar `CHIP_MAGELLAN` por
  padrão — mudar isso reordenaria essas checagens sem necessidade.
- `ac_get_llvm_processor_name()` devolve a string de ISA (`"gfx1100"` para
  `CHIP_TITAN`/`CHIP_MAGELLAN`) usada pelo desmontador do próprio ACO
  (`aco_print_asm.cpp`), não só para exibição — por isso ela **não** foi
  trocada pelos números de referência abaixo sem verificação de que são
  nomes de target válidos do LLVM/AMDGPU.

## Números "gfxNNNN" — referência do projeto, não verificados contra LLVM

| Nome | gfx (referência do projeto) |
| --- | --- |
| Titan (530) | gfx1040 |
| Ariel (540) | gfx1104 |
| Triton (550) | gfx1104 |
| Magellan (940) | gfx1102 |
| Galileo (950) | gfx1102 |
| Juno (960) | gfx1201 |

Esses números foram passados pelo usuário como identificação/referência do
projeto. **Não foram verificados** como nomes de target reais do LLVM/AMDGPU
por este projeto, e por isso **não** substituíram o que
`ac_get_llvm_processor_name()` retorna de fato (que segue `"gfx1100"` para
Titan/Magellan, o valor já testado nesta sessão inteira sem incidente). Dois
pares de chips compartilham o mesmo número (Ariel/Triton = gfx1104,
Magellan/Galileo = gfx1102) — isso é normal neste código, que já faz o mesmo
com hardware AMD real (`CHIP_POLARIS11`/`CHIP_POLARIS12`/`CHIP_VEGAM` também
compartilham `"polaris11"`).
