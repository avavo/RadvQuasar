# BCnShim (componente binário)

`vulkan.samsung.so` — 3.407.872 bytes,
sha256 `4e6df07db09475572fbff730a739c3b809e207097936b252600c1cd30d5e02ea`.

Proveniência informada pelo PR #10: extraído byte a byte da frente do
`vulkan.quasar.so` do pacote `Quasar-S24FE-20261212-BCnShim.zip`
(meta.json do pacote: "BCnShim v1.0.12"). O PR identifica o módulo como BCnShim do Kirimu
(strings no binário: `BCnShim (SPAL + BC4-7 via ASTC)`, `Kirimu`,
`BCNREAL:`, `/data/bcnshim/bcnshim.conf`, SONAME `vulkan.samsung.so`,
só o objeto `HMI` como interface Vulkan/HAL, 0 exports `vk*`).

Não é o BCnShim v1.0.9 conhecido aqui (3.184.904 B, sha256 `5444549d…`):
este é maior e tem hash diferente, consistente com uma versão mais nova.
O código-fonte do BCnShim não está disponível; por isso ele entra como
componente binário, exatamente como no pacote que funciona. Crédito: Kirimu.
