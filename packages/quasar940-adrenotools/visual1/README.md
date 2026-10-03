# Quasar-v0.2.3-visual1 — diagnóstico do Cuphead

> **Substituído (2026-10-03).** Diagnóstico da bisseção do Cuphead, já concluída. A correção está no [visual5](../visual5/README.md). Mantido como registro do instrumento.

**Não é correção nem release final 0.2.3.** Base 0001–0022 + diag6 +
instrumentação visual1; não contém a proposta 0023 de hang.
[Metadados](meta.json) e [addon reproduzível](../../../quasar/radv-integration/mesa-26.3-devel/cuphead-visual1-20261003/README.md).

Em 2026-10-03 foi localizado o ZIP completo
`C:/Users/usuario/Downloads/AMD_RADV_Quasar_v0.2.3_visual1.zip`, também em
`C:/Users/usuario/AppData/Local/Temp/quasar-visual1-pkg/`.
Abertura do arquivo confirmou dois membros na raiz: `meta.json` e
`vulkan.quasar.so`, identidade `Quasar-v0.2.3-visual1` e API mínima 34.
Não foram coletados hashes adicionais, como solicitado para esta milestone.

Compilação reportada na sessão anterior e artefatos locais presentes;
**envio ao aparelho, seleção/carregamento e teste visual1 no Cuphead não
constam do registro**. Não chamar existência do ZIP de PASS no jogo.

Instrumentação requer logger diagnóstico e diretório gravável. Pode alterar
timing e serializar submits como diag6; não medir FPS de produção com ela.
Omissão por fragment shader serve para localizar candidatos, não para entregar
o jogo com efeitos desabilitados.

[Sessão/A-B/estado](../../../docs/investigations/cuphead-0.2.3/README.md).
