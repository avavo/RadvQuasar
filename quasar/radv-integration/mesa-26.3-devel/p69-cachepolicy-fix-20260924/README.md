# P6.9 (parte 2) — dois fixes de cache-policy GFX10 vs GFX11 (2026-09-24)

> **Correções (2026-10-01), depois de P6.9c:**
>
> - **A causa da variabilidade foi encontrada em P6.9c:** o bloco Samsung
>   `CVC_*` (dwords de contexto `0xdd..0xe3`) nunca era escrito pelo Quasar e
>   herdava o estado do cliente anterior. Patches 0008–0010,
>   [`../p69c-register-layout-20260927/`](../p69c-register-layout-20260927/README.md).
>   O "próximo passo" `RADV_XCLIPSE_CBGL2` deste README ficou sem objeto e não
>   foi testado.
> - **A mudança de posição de bits (item 2 abaixo; "fix #1 de P6.9" nos docs
>   de P6.9c) está errada.** O header do 940 (`gc_10_4_0_sh_mask_m2.h`) mantém
>   `CB_RMI_GL2_CACHE_CONTROL` nas posições GFX10.3, e a captura stock
>   (`0x00800040`) concorda; este patch emite `0x00880004`.
>   Desfeita por padrão pelo patch 0016
>   ([`../rmilayout-default-20261001/`](../rmilayout-default-20261001/README.md)),
>   medido no S926B: o ICD passa a escrever `0x00800040` como o stock.
>   A mudança de valor (item 1, `CACHE_NOA` = 2) está certa. A premissa "o
>   hardware de cache é GFX11" vale por campo, não por registro:
>   [auditoria](../../../docs/register-layout-audit-20260927.md).
> - **Ordem de aplicação:** a série canônica usa `p63/0002` (não `p63/0001`),
>   seguido de `0003`…`0006`. Este patch aplica igual sobre as duas, porque os
>   dois arquivos que toca não diferem entre elas; a ordem completa está em
>   [`../README.md`](../README.md).

**Não fecha o P6.9.** Dois bugs reais de encoding corrigidos (mesma classe
já provada em P6.6: `info->gfx_level`, mascarado para GFX10_3 neste chip
híbrido, usado onde o hardware real de cache/RMI é GFX11 e precisa de
`info->desc_gfx_level`), mas nenhum dos dois — nem um terceiro diagnóstico
de sincronização testado na mesma sessão — explica a variabilidade de
`fs_invocations` que é o objetivo do P6.9. Ver
[`RESULTS.md`](../../../../data/devices/SM-S926B/2026-09-24-p69-cachepolicy-02/RESULTS.md)
para o achado principal desta sessão (o padrão de perda é por bloco de
tela alinhado a 16/32px, não por geometria do triângulo — corrige a leitura
de P6.7).

`0007-p69-cachepolicy-fix.patch` aplica sobre os seis patches anteriores
(`0001`, `0001`-de-p63, `0003` a `0006`, nessa ordem — `0002` de p63 é
redundante para os dois arquivos que este patch toca e não precisa ser
aplicado antes dele). Dois arquivos:

## `src/amd/common/ac_cmdbuf.c` — dois fixes mantidos

1. `cache_no_alloc` (dentro de `gfx10_init_graphics_preamble_state`):
   `V_02807C_CACHE_NOA_GFX10` (valor 1) e `V_02807C_CACHE_NOA_GFX11`
   (valor 2) são políticas de cache **numericamente diferentes** no
   silício real, não uma constante renomeada. Alimenta `COLOR_RD_POLICY`
   em `CB_RMI_GL2_CACHE_CONTROL`. Evidência capturada: stock programa
   `COLOR_RD_POLICY=2`, Quasar (antes do fix, chaveado por `gfx_level`)
   programava `1`.
2. `CB_RMI_GL2_CACHE_CONTROL`: a posição de bits de `COLOR_WR_POLICY`/
   `DCC_WR_POLICY` muda entre GFX10(.3) (bits 6:7 / 4:5) e GFX11
   (bits 2:3 / 0:1) — não é só uma renomeação de macro.

Os dois já usavam `info->gfx_level >= GFX11` para escolher a codificação;
trocados para `info->desc_gfx_level >= GFX11`, idêntico ao mecanismo já
provado no fix de formato de descritor do P6.6. Testado 10× em cada
geometria (triângulo pequeno e `QUASAR_BIG_TRIANGLE`): sem regressão
(`guard_violations=0`, cópia consistente, sem hang), mas também sem
mudança na variabilidade de `fs_invocations` — **REJECTED como causa do
P6.9**, mantido como correção de encoding independente e correta.

## `src/amd/vulkan/radv_cmd_buffer.c` — um diagnóstico novo, off por padrão

`RADV_XCLIPSE_PS_PARTIAL_FLUSH` (mesmo padrão lazy-static dos knobs do
P6.7): emite um evento `V_028A90_PS_PARTIAL_FLUSH` real logo após o draw.
Motivado por evidência direta de decode de IB: `radv_cmd_buffer_after_draw()`
já pede esse flush bit, mas ele nunca aparece materializado no command
stream Quasar capturado (P6.7/P6.8). Distinto do par stock
`RELEASE_MEM`+`ACQUIRE_MEM` já testado e rejeitado em P6.8 (aquele é uma
cerca de memória/cache; este é uma espera de conclusão de shader engine).
**Testado 10× em cada geometria: REJECTED**, mesma distribuição conhecida,
sem hang, sem regressão. Mantido desligado por padrão, não promovido.

## Regressão

`copy_mismatch`/`guard_violations=0` (P6.6) intactos. Eixo D de vida útil
de contexto (P6.9 parte 1) não re-testado nesta parte, sem motivo para
mudar. Nenhuma das restrições da seção 15 do P6.9 (`EMIT_MEM_SYNC`,
guard-band, `RELEASE_MEM`+`ACQUIRE_MEM`, `VGT_SHADER_STAGES_EN`, timing
hacks) foi repetida.

## Próximo passo já identificado

`RADV_XCLIPSE_CBGL2=1` / `debug.radv_xclipse_cbgl2` — knob já existente
em `radv_queue.c` (`radv_xclipse_cb_gl2()`, não adicionado nesta sessão),
nunca antes exercitado, que troca a política de cache GL2 de CB/DB de
STREAM+NOA (padrão atual) para LRU completo. Comentário do próprio código:
*"The 530 has one L2 slice (the 920 has four), where no-allocate may
behave differently"* — o 940 (este chip) tem `num_tcc_blocks`/
`memory_channels`=4 como o 920, não 1 como o 530.
