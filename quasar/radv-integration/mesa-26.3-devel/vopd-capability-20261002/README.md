# 0020 — respeitar a capacidade VOPD no ACO

Base: Mesa `26.3.0-devel` `e1f3f372` + 0001–0019. Aplicar
`0020-honor-vopd-capability.patch` depois de 0019.

O RADV já passa `has_vopd=false` no caminho Xclipse/GFX11 híbrido. ACO copia
essa flag para `program->dev.has_vopd`, mas `schedule_vopd()` só verificava
gfx_level e wave_size. Com isso, emitia `v_dual_mov_b32` mesmo com a capacidade
desligada. O patch acrescenta a capacidade ao guard, mantendo as outras duas
condições. Não força wave64 nem desliga o scheduler inteiro.

No S926B, `robust_texel` padrão deixava 32 sentinels e houve timeout de GPU.
Com **o mesmo 0019**, somente `ACO_DEBUG=nosched-vopd`, passou; com 0020,
sem essa variável, passou também. Dumps ACO mostram VOPD antes, ausente depois.
Os sete casos compute passam em padrão e wave64; load e store de R32_UINT
têm readback, guardas intactas. Regressão 220/220, ABI/P6/AHB preservados.

A comparação com JimVulkan `a541db3` localizou o guard equivalente que o
porte não carregava. Sua correção de partial NSA (`d58ca5e`) **não foi copiada**:
os probes `textureGrad`/`textureGradOffset` já passam no 940 com 0019, inclusive
um sample com tail de três VGPRs no dump.

**PROVEN:** correção deste defeito de geração de código/executabilidade nativa.
**NOT TESTED:** Cuphead/GTA com 0020. Não afirmar que a corrupção visual ou os
TDRs desses jogos estão resolvidos. Transform feedback continua FAIL.
`s_delay_alu` permanece igual ao 0019; sua flag separada não é alterada aqui.
O underflow de idade no addon diagnóstico também continua pendente.

O ZIP `AMD_RADV_Quasar_v0.2.0.zip` é **produção 0001–0020**, sem addons:
não inclui WAIT_AVAILABLE/observador/UF0 dos diag3/4. O A/B causal desta rodada
foi 0019 → nosched-vopd → 0020, não diag4 → 0020.

[Resultados, comandos e hashes](../../../../data/devices/SM-S926B/2026-10-02-vopd-fix-09/RESULTS.md).
