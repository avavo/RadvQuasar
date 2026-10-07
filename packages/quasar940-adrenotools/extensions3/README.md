# Quasar v0.2.5 extensions3 — candidato

**Não é o perfil ativo.** Perf-restored continua sendo o controle Cuphead
validado. Composição: 0001–0029 + 0033–0042; 0030–0032/BCn/ASTC e addons
upload/draw fora. Preserva ID/nome e desempenho seguro.

Acréscimos: EXT_debug_marker (0040), EXT_pipeline_properties (0041),
NV_fragment_shader_barycentric (0042). Enumeração final direta: **226 device,
8 instance, Vulkan1.4.363**. Wrapper final ainda INCOMPLETE pela queda do ADB;
etapa extensions2 mediu 209 device/24 instance. Não prometer total da UI.

Replay39/114 e build Android PASS. 0040/0041 CPU/API foram provados no
extensions2, direto/Wrapper, com controles negativos; reexecução final
pendente. Barycentric final passa em quatro rotas diretas, wrong=0/guards=0.
Regressão: 57 cenas por build, 52 executadas/cinco SKIP iguais, counters
estáveis; comparação dos readbacks ainda pendente. Host128/128 PASS.
Cuphead, FPS e CTS do candidato NOT TESTED.

Arquivo em Downloads PC: `AMD_RADV_Quasar_v0.2.5_extensions3.zip`,
4.212.368 bytes, SHA256
`d5d3b8780b81da337e06e71c3a36f400c1c462e15d6b07efd1d1eaac20d7d658`.
SO18.267.504 bytes, SHA256
`a263bc7e216d3905af7162a8e67ef7d5c852262fc3d73e7cb7e9c85e3cebd440`.
Três entradas: SO, meta e licença. Não enviado/selecionado no aparelho
nesta etapa; pacote perf-restored original não sobrescrito.

[Provas e próxima validação](../../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/RESULTS.md) ·
[Contratos](../../../quasar/docs/vulkan-extensions.md) ·
[Triagem de 20, não 20 anúncios adicionados](../../../quasar/docs/vulkan-extension-expansion.md).
