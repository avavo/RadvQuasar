# Quasar — módulo ativo

O perfil ativo é o **v0.5.0**, com Mesa `31ffcd5c6056fe6c07d7fca86ecef1ba7fc49183`.
Ele integra RE4 V4, CPU V7.4 e XPC-08. A compilação Android ARM64 foi
verificada. Os testes em dispositivos 530, 920 e 940 continuam pendentes.
Veja a [revisão de integração](../docs/investigations/quasar-050-integration.md)
e o [manifesto de fontes](radv-integration/vendored-mesa-v050/source.json).

## Histórico dos perfis

A integração experimental de BC7 segue documentada na linha **v0.4.9AP** para
Xclipse 530 e 920. A AP acrescenta uma representação ASTC 4x4 experimental
para BC7 na 530. A validação visual e de memória no A55 continua aberta; a
920 também aguarda teste em um S22. Consulte as notas da
[AP no A55](docs/a55-v049ap-bc7-astc.md) e da
[AI na 920](docs/xclipse-920-v049ai-review.md).
A [revisão do WSI da 530](docs/xclipse-530-v049ah-linear-wsi.md) descreve a
mudança e os limites da evidência.

A candidata de pacote mais recente gerada para o A55 é a **v0.4.9AV**. Ela reúne o
sinal de conclusão no último ioctl de uma submissão dividida e o orçamento
dinâmico de memória da Xclipse 530. A compilação ARM64 e o ZIP foram conferidos;
os testes de Pokémon Legends: Z-A e Resident Evil Village no aparelho continuam
pendentes. Veja o [relatório da candidata AV](docs/v049av-pokemon-re8-a55-20261221.md).

[Build](BUILDING.md) · [Estado](../docs/status/STATUS.md) · [Scripts](scripts/README.md)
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
