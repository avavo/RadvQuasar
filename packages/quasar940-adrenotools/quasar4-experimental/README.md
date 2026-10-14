# Quasar: quatro extensões experimentais

`Quasar-v0.2.6-quasar4-experimental.zip` (arquivo local), formato AdrenoTools,
Android arm64/API 34, Xclipse 940. [Metadados](meta.json) e
[hashes](artifact.json). Este candidato está separado do perfil MAGELLAN ativo.

Implementa `VK_QUASAR_performance_hints`, `VK_QUASAR_execution_hints`,
`VK_QUASAR_frame_control` e `VK_QUASAR_performance_telemetry`.
ABI privada v1, não registrada no Khronos. Habilitação antes da criação
da instância: `RADV_QUASAR_EXPERIMENTAL_EXTENSIONS=1`, ou propriedade Android
`debug.radv_quasar_extensions=1` quando permitida. Por padrão não anuncia as quatro.

O emulador precisa integrar o [SDK e suas chamadas](../../../quasar/extensions/README.md)
para fornecer metas e medidas. HIGH/MAX não impõem frequência; os targets e
relatórios reais são encaminhados ao ADPF quando disponível. Não há controle
direto de clocks ou apresentação.

[Validação no aparelho](../../../data/devices/SM-S926B/2026-10-12-quasar4/README.md):
discovery/gating, API/lifecycle, ADPF e GPU fill/readback com zero erros e
guardas intactas. Os contadores de erro GPU permaneceram iguais. Não foram
medidos ganhos de FPS em jogos; Eden e CTS ainda não foram validados.
[Teste posterior do Wrapper instalado no Winlator 7.1.4x-cmod](../../../data/devices/SM-S926B/2026-10-12-quasar4-wrapper/README.md)
confirmou que ele filtra as quatro, mesmo com opt-in. O ZIP implementa o
contrato no ICD; suporte no Wrapper exige integração adicional.

[Fonte/patches reproduzíveis](../../../quasar/radv-integration/magellan-quasar-hints/README.md).
O ZIP contém apenas `meta.json` e o mesmo `vulkan.quasar.so` testado.
