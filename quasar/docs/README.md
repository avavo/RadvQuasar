# Contratos técnicos do módulo

Referência de implementação; relatos ficam em `data/devices/` e
`archive/documentation/`. [Estado vigente](../../docs/current-status.md).

| Área | Documentos |
| --- | --- |
| Compute/limites | [Matriz](compute-matrix.md), [NIR](nir-acceptance.md), [ABI](radv-quasar-abi.md), [design](DESIGN.md) |
| Graphics/compatibilidade | [Evidência](graphics-evidence.md), [DXVK](dxvk-compatibility.md), [register layout](register-layout-audit-20260927.md) |
| Extensões Vulkan | [Contagens/contratos](vulkan-extensions.md), [triagem de 20 e Wrapper](vulkan-extension-expansion.md) |
| Paridade 14/10 | [Extensões, filas, proteção Samsung e BCn](../radv-integration/magellan-quasar4-parity/README.md) |
| VK_QUASAR experimental (4 implementadas) | [SDK e contrato](../extensions/README.md), [candidato/testes](../radv-integration/magellan-quasar-hints/README.md), [proposta original](vk-quasar-performance-proposal.md) |
| 0.2.5 geometria (em teste) | [0025](../radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md), [fechamento geom2](../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md) |
| Identidade | [Evidência resumida](EVIDENCE.md), [nomes Xclipse](xclipse-naming.md) |
| Fonte recebida | [p71e](p71e-source-review-20261001.md), [hang do colaborador](gpu-hang-hipotesis-20261003.md) |
| Cuphead 0.2.3 (resolvido) | [Investigação](../../docs/investigations/cuphead-0.2.3/README.md), [0024](../radv-integration/mesa-26.3-devel/wrapper-driver-id-20261003/README.md) |
| Level 2 histórico | [Sessão 2026-09-29](level2-20260929/README.md) |
| Bring-up antigo | [Arquivo do módulo](../../archive/documentation/module/) |

`level2-20260929/tools/` contém probes consumidos por builds atuais;
esses caminhos não foram movidos como se fossem só texto antigo.
Roadmap único vigente na [raiz](../../ROADMAP.md).
