# Quasar v0.4.9b e revisão do commit 1fb017bd

A revisão usa o [commit 1fb017bd do JimVulkan](https://github.com/JimVulkan/radv-xclipse/commit/1fb017bd6fd0509b82f08463b89b53d05409b35f)
e seu pai `cc87fdf`. O diff cobre 89 arquivos. O Quasar mantém a base Mesa
`327149eb7eb` e as opções da 0.4.9a. O código da 0.4.9b usa as interfaces e os
helpers dessa árvore. A autoria de JimVulkan é registrada como referência técnica.

## Comportamento na 0.4.9b

| Mudança | Efeito e alcance |
| --- | --- |
| Descritores de textura do Xclipse 940 | `RADV_XCLIPSE_PERFMOD` seleciona de 0 a 7. O padrão passa para 7, valor observado no driver Samsung para o 940. Pode alterar desempenho e precisão da filtragem anisotrópica. |
| Texturas roxas em GTA V e RE9 | O commit de referência retira uma conversão que forçava FP16 a arredondar para zero. O Quasar já preservava a política de arredondamento do shader. |
| FMASK e CMASK em MSAA | `RADV_XCLIPSE_FMASK=1` ativa a rota experimental de compressão em alvos de cor de 2 e 4 amostras. O fetch de FMASK aplica a seleção de fragmento no shader. O descritor de cor evita reaplicar a seleção. Fast clear de cor e DCC ficam desativados para MSAA do 940. |
| Localizações de amostra | A consulta de grade retorna zero para 8× no 940, em acordo com a máscara já anunciada pelo dispositivo. |
| `R4G4_UNORM_PACK8` e texel buffers escalonados | O 940 passa a anunciar leitura e transferência para RG44. O clear empacota R e G e escreve o byte como `R8_UINT`. Formatos escalonados suportados pelo descritor podem ser expostos como uniform texel buffers. |
| Cauda de mipmaps em imagens 3D sparse | Quando o mip 0 já pertence à cauda e ocupa vários blocos em Z, a consulta informa todo o armazenamento da cauda. Isso permite vincular também as fatias posteriores. |
| MinLOD | `RADV_XCLIPSE_MINLOD=1` aplica o mínimo da vista a amostras com LOD explícito em descritores GFX11 uniformes. A opção é experimental. |
| Atômicas de ponto flutuante | O caminho ACO do 940 usa compare-and-swap inteiro para add de 32 bits e min/max de 32 e 64 bits em memória de buffer, global e compartilhada. O min/max de 64 bits compara padrões IEEE, incluindo zero com sinal e NaN. Helper invocations de fragmento ficam fora das tentativas de swap. |
| Comandos redundantes | Viewport, scissor, depth bias e blend constants iguais aos valores gravados evitam marcar estado para emissão de novo. O shader compute já prefetched evita uma segunda emissão de prefetch. |
| Alocação e mapeamento | `RADV_XCLIPSE_ALLOC_2GB=1` limita a 2 GiB o tamanho de um buffer ou de uma alocação individual e a propriedade Vulkan correspondente. O teto de heap reportado de `QUASAR_RAM` é outro controle. Mapeamento em endereço fixo e reserva no unmap exigem suas features habilitadas. |
| Cooperative matrices | `RADV_XCLIPSE_COOPMAT=1` reexpõe WMMA experimentalmente no 940. A exposição padrão foi desativada. |
| Android Hardware Buffer | Se o mapper falhar, o 940 pode tentar um layout linear para RGBA/RGBX de uma camada e um único FD com uso de CPU, desde que a alocação comporte o stride reportado. |
| Cache e WSI no Android | O cache pode cair no diretório de cache do app quando os caminhos usuais e o diretório do módulo falharem. O fallback valida o nome de pacote. O ICD só anuncia headless surface em builds com suporte WSI. O Zstd usa nível 1 no Android quando habilitado. |
| PGO e ThinLTO | O builder aceita `-GenerateProfile`, `-ProfileData` e `-ThinLto`. O perfil precisa ser coletado com a mesma fonte do Quasar e os mesmos parâmetros de compilação. O perfil externo foi treinado para o binário do JimVulkan no 920. O tempo de gravação informado naquele repositório pertence àquele teste. |

## Partes da referência que exigem trabalho adicional

- **Xclipse 960, 950 e outros modelos.** O commit acrescenta regras de identificação,
  registradores e binning por chip, além de variantes de handles do gralloc no S26.
  O pacote Quasar continua direcionado ao 940. Os limiares de ZPP e as reduções de
  flush do 530/920 exigem aferição com os registradores e a sincronização de cada GPU.
- **FP64 geral.** A referência expande operações em SPIR-V/NIR e acrescenta
  rotinas de divisão, raiz e FMA ao softfloat. O lowering de min/max atômico do
  Quasar cobre a comparação nas CAS, sem implementar a biblioteca FP64 geral.
- **Filtros em shader.** A referência reconstrói filtros min/max por texel gather, trata
  MinLOD implícito, derivadas, fetch e vários tipos de textura, e implementa fallback
  para algumas amostras 3D. O opt-in do Quasar cobre apenas as amostras explícitas
  compatíveis descritas acima.
- **Formatos e imagens auxiliares.** A referência inclui 4:2:2 empacotado com
  swizzle, ASTC/ETC/BC nativo linear, host image copy de blocos, vistas 2D de
  volumes e uma imagem RGBA auxiliar para RGB de 96 bits. Esse último caminho
  exige manter as duas representações sincronizadas após upload, clear, cópia e
  gravação por CPU. Esses caminhos completos seguem pendentes.
- **Contadores e sincronização.** A referência migra queries NGG de GDS para um
  BO, acompanha a troca de estado em buffers secundários e altera coerência DLC,
  hazards de EXEC e prefetch por GPU. A migração precisa alinhar a ABI dos
  argumentos do shader, o layout do contador, a leitura de resultados e a submissão.
  Ela segue pendente na 0.4.9b.
- **Compilador.** Já estavam presentes a redução de waits na desalocação de
  VGPRs, a marcação de spills LDS, a DCE de splits, a troca de max por OR quando
  só interessa comparar com zero e parte do scheduler ILP. A árvore também já
  traz o gerador e os testes das regras algébricas citadas e mudanças de
  `nir_opt_intrinsics` e `nir_opt_sink`. O unroll exato adicional, o caminho
  escalar FP16 e os demais ajustes de geração/caches merecem validação própria.
- **Diagnósticos e build.** O censo de formatos, as amostras de log e a telemetria
  específicas do JimVulkan não alteram a semântica Vulkan. O Quasar já dispõe de
  logs de memória, rastreamento sparse e contadores de submissão. Os ajustes de
  scripts de Wayland/glibc e a ABI de bibliotecas externas de gralloc pertencem a
  outras configurações de build.

## Validação

A compilação Android arm64 API 34 com ThinLTO concluiu os 888 alvos. Cinco
combinações de opções de alocação e cooperative matrices passaram no host.
Oito padrões FP64, incluindo infinidades e zeros com sinais distintos,
passaram na verificação da chave de ordenação usada nas atômicas.
O pacote passou na verificação dos CRCs, das dependências ELF, dos símbolos
de entrada do ICD e da ausência de símbolos de depuração.
FMASK, filtragem, compatibilidade e desempenho em jogos dependem de execução
no aparelho. O perfil da 0.4.9a continua disponível por `QUASAR_RAM=1`.
