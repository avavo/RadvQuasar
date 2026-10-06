# Cuphead draw1 — diagnóstico, não fix

**Desativado em 06/10 pelo rollback solicitado.** Investigação interrompida;
não houve carregamento confirmado do draw1 no Cuphead. Perfil ativo:
[perf-restored](../perf-restored/README.md), título limpo confirmado;
rollback29 foi FAIL visual relatado pelo usuário.
As provas abaixo são controles nativos, não prova de correção do jogo.

Produção 0001–0039 + addon completo de captura draw1, substitui upload2;
não é patch 0040. Retém os fixes GPU e 0039. ASTC continua opt-in.

Até 96 pares PS/VS com estado ligado, SPIR-V/código quando disponíveis,
descriptors e UBOs já mapeados; até quatro snapshots brutos BC3 1024×512
com BO idle verificado sem espera e mapeamento somente leitura. Dados privados
sob TMPDIR `/data/`. Não omite draws nem altera bytes/comandos GPU.
`CUPHEAD_DRAW_CAPTURE=0` desativa somente a captura por draw, não upload2.
I/O/retention de debug podem alterar timing: não usar para benchmark.

Replay 39+1/116 arquivos e build PASS. Recorder bruto validado contra os
524.288 bytes da imagem conhecida concluída; sete passes e UBOs conhecidos
também passam no S926B. **Cuphead NOT TESTED neste pacote** até confirmar
seleção/carregamento; upload2 permanece TESTED/FAIL.

ZIP `AMD_RADV_Quasar_v0.2.5_cuphead-draw1.zip` enviado ao Download PC/celular,
4.430.246 bytes, SHA256 `fee90b630d0220dccd558500b9300620e5bef0a28cbd01f805b3d983f7f176d9`.
SO 18.364.296 bytes, SHA256 `728d95e8eefe9925045dee789b49b44c61e06930ae400701fa1d1b7b0e824beb`.
[Fonte/limites](../../../quasar/radv-integration/mesa-26.3-devel/cuphead-upload-20261006/README.md)
e [evidência](../../../data/devices/SM-S926B/2026-10-06-cuphead-upload-36/RESULTS.md).
