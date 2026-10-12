# reengine fix r8

**O RE2 DX12 ainda apresenta defeitos de roupa, cabelo e plantas com esta
versão.** O nome do pacote identifica a sequência de desenvolvimento;
não representa uma correção completa validada na partida.

A r8 melhora a conversão BC7→ASTC 4×4 em amostras reais de normal/roughness
do RE2. Mantém os caminhos BC1–BC3 e BC5 da r7. O tamanho das alocações
ASTC permanece igual ao da r7; o encoder novo custa mais tempo de upload.

A instalação foi confirmada por maps e SHA256 no aparelho local. Os
defeitos visíveis continuaram. Em uma nova abertura controlada, somente
BC7 foi desviado para RGBA8 com `RADV_XCLIPSE_BC7_ASTC=0`; a roupa molhada
continuou defeituosa. O override temporário foi retirado do atalho depois
do teste, sem fechar ou reabrir automaticamente a partida.

O perfil usado mantém `DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0` para o
Winlator deixar a emulação BCn a cargo do driver. BC5 UNORM e BC7 2D usam
ASTC por padrão no driver; não é preciso acrescentar a variável BC7_ASTC
para habilitar esse padrão. As variáveis de FEX, cache, sincronização e
apresentação já ajustadas no contêiner são uma configuração separada.

## Artefato

- ZIP: `RADV_Quasar_v0.2.5_reengine_fix_r8.zip`
- ICD: `vulkan.quasar.so`, 18.430.128 bytes
- SHA256 ICD: `0d0210db5ac9dadba3bdc608be3b6fb6c78cbc969452e3e48eaa24c0455ef82c`
- SHA256 ZIP: `6087e1f87149dcc615ad31be5762da41c7eb728f6d6e00a8aed40472a30ba748`
- Patch novo: `0057-xclipse-bc7-astc-partitions-independent-channels.patch`

O ZIP original e seu `meta.json` foram preservados. A indicação de teste
ingame pendente na descrição corresponde ao momento de empacotamento;
o resultado posterior e os limites estão documentados em
[RE2 r8: materiais e teste sem ASTC](../../../docs/investigations/re2-r8-materials-20261011.md).
