# Quasar 4 + compatibilidade RGB8/P010

ZIP para importar no AdrenoTools/Winlator: Quasar-v0.2.6-quasar4-compat-AdrenoTools.zip.
Contém somente meta.json e vulkan.quasar.so na raiz. Selecione
**Quasar 4 + RGB8 P010 compat** no contêiner depois da importação.

Preserva as quatro extensões privadas ABI v1. Neste pacote a descoberta fica
ativa por padrão apenas no Xclipse 940, inclusive na consulta direta do menu
do Winlator. Não precisa de setprop para ativar. Um valor explícito 0 em
RADV_QUASAR_EXPERIMENTAL_EXTENSIONS ou debug.radv_quasar_extensions desativa.
A aplicação ainda precisa habilitar as extensões/features e usar suas chamadas.
A ponte Wrapper/Wine corrigida continua necessária para a rota Windows; a
instalação já feita no celular pode ser mantida. Este ZIP não altera essa ponte.

## Correções incorporadas

- RGB8 UNORM usa RGBA8 internamente nos usos validados: imagem 2D optimal,
  uma amostra, sampled/transfer/host copy, sem flags adicionais. Memória custa
  quatro bytes por pixel. Não amplia esse fallback para storage, attachment,
  blit, sRGB, BGR, sparse, mutable ou AHB RGB8. RADV_XCLIPSE_RGB8=0 desativa.
- Alguns AHB Android P010 com acesso CPU e layout Samsung reconhecido podem
  ser importados/amostrados com nearest, conforme os casos anteriores até
  1920x1080. Layouts desconhecidos e P010 GPU-only são recusados. Decoders e
  câmeras reais não foram validados.
- Remove o anúncio de filtragem linear nos formatos R10X6/R12X4 e YCbCr 420
  de dois planos de 10/12 bits afetados pelos erros anteriores. Nearest e
  transfer permanecem nos usos suportados.
- PVRTC permanece externo: Quasar_format_p23_tools_arm64.zip contém a
  ferramenta PVRTC1 -> RGBA e sua licença. O carregador do jogo/emulador deve
  integrá-la. O driver não anuncia PVRTC nem beneficia automaticamente jogos.

## Validação e limites

Os componentes separados já tiveram testes no SM-S926B. Esta combinação
compilou, passou no replay integral dos fontes e no teste host da descoberta
(padrão, overrides e restrição de hardware). O ELF e o ZIP foram conferidos.
**Este binário combinado ainda não foi retestado no celular.** Nenhuma medida
nova de FPS, energia, CTS, jogos ou materiais do RE2 foi realizada.
ABI experimental privada, sem registro Khronos. HIGH/MAX continuam hints;
o driver não força frequência e respeita os mecanismos públicos do Android.

## Fontes

Quasar4-compat-source.zip contém o perfil, patches, SDK privado, fontes Quasar,
scripts e licenças. Base Mesa 26.3.0-devel:
https://gitlab.freedesktop.org/mesa/mesa/-/tree/e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35
Os patches são aplicados na ordem de source/radv-integration/
magellan-quasar4-compat/profile.json. P0/P1 só foi adaptado para evitar a
duplicação de quasar-source-dir no Meson; todos os hunks do driver são iguais.
O perfil MAGELLAN ativo e os ZIPs anteriores não foram substituídos.
