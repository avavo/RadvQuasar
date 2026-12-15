# Quasar — módulo ativo

O perfil de código atual é **v0.4.9AH**. O build ARM64 e os testes de layout no
host passaram. O vídeo no A55 ainda precisa de validação no aparelho.
A [revisão do WSI da 530](docs/xclipse-530-v049ah-linear-wsi.md) descreve a
mudança e os limites da evidência.

[Build](BUILDING.md) · [Estado](../status/STATUS.md) · [Scripts](scripts/README.md)
· [Testes](tests/README.md) · [Ferramentas](tools/README.md)
· [Integração e histórico](radv-integration/README.md).

A GPU Xclipse 540/ARIEL do Exynos 1580 passou o triângulo Vulkan direto e
16 padrões BCn no pacote V. A cobertura desses probes não estabelece estabilidade
em jogos ou conformidade CTS. Consulte a
[validação do pacote V](docs/xclipse-540-a56-v049v-validation-20261214.md).

## Suporte experimental em desenvolvimento

A versão **v0.4.9X** acrescenta os perfis estáticos Xclipse 920 (Exynos 2200)
e 530 (Exynos 1480), mantendo os perfis 940 e 540. A validação dos dois chips
novos em hardware está pendente. Consulte
[integração e limites](docs/xclipse-920-530-v049x-static.md).
