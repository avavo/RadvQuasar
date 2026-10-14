# Quasar 4 Compat 6 R2 — correções com testes direcionados na GPU

Esta revisão aplica mudanças ao ICD Android arm64, sobre a Compat 5. A R2 foi executada no SM-S926B. Biblioteca: `ff2d1710052fbab7f853ee79bc4856137cd5159e2840c609b9d4f1826c39cc82`. Evidências e limites estão em `data/devices/SM-S926B/2026-10-13-compat6-device/validation.json`. São testes direcionados, não certificação Vulkan, de jogos ou de DX12 Ultimate.

| Pedido | Alteração aplicada | Evidência disponível |
|---|---|---|
| Switch e DX9–11 | Protocolo de contadores de oclusão do Xclipse 940: configuração dos contadores e `PIXEL_PIPE_STAT_DUMP`. | R2: 40 contagens/cópias na GPU aprovadas. A Compat 6 anterior passou nas 51 verificações executadas pelo Faux. Isso corrige a falha concreta de oclusão; não certifica todos os jogos. |
| DX12 e mesh | Reutiliza o compilador e pipelines RADV. No Xclipse 940, a GPU lê os parâmetros indiretos e gera draws diretos por meio do backend DGC existente; evita `DISPATCH_MESH_INDIRECT_MULTI`. | R2: 45 casos aprovados, com draws diretos, indiretos, draw IDs, contagem zero e contagens produzidas na GPU. Multiview, secondary buffers e shaders mais complexos ainda precisam de testes adicionais. |
| Task shaders | O teste de submissão conjunta GFX/ACE foi rejeitado pelo SGPU com EINVAL. | `taskShader=false` na R2. `meshShader=true` e `VK_EXT_mesh_shader` continuam disponíveis. Não certifica DX12 Ultimate. |
| Extensão exclusiva do stock | Capacidade privada de apresentação compartilhada, condicionada ao backend Android e à disponibilidade de front buffers. A liberação sem semáforos de espera mantém a ordem da queue. | R2: 16 liberações de buffers reais, alternando zero/um semáforo, com fences e pixels corretos. Na Compat 6 anterior, o Faux enumerou 261 extensões e nenhuma exclusiva do stock. A execução pública de shared-present/compositor ainda precisa de testes; Wine/WSI pode apresentar outra lista. |
| Formatos RGB | 18 formatos RGB/BGR8, RGB16 e RGB32 usam armazenamento RGBA/BGRA equivalente em imagens optimal. Cópias por componente usam R8_UINT, R16_UINT ou R32_UINT; RGB32 emulado evita o endereçamento nativo de 96 bits. O caminho linear nativo continua separado. | R2: 74 verificações de transferências/amostragem e 146 com host copy aprovadas. Inclui swizzles, mipmaps e arrays. A referência sRGB nativa, medida separadamente no stock e Quasar, coincide nas 256 entradas; a tolerância do teste não foi ampliada para aprovar os formatos novos. |
| Texturas BC e ASTC | BC5/BC7 sem recompressão ASTC por padrão; ASTC 8×8 nativo. | Uma textura real de cortina, com 12 mipmaps, coincidiu byte a byte com o stock em texelFetch. A comparação anisotrópica ficou em até 1/255; trilinear explícito mostrou diferenças maiores, ainda sem diagnóstico. A cena Pipeline Barriers continua com artefatos coloridos. Não declarar todas as texturas corrigidas. |
| PVRTC automático | Decoder compute PVRTC1 de 2/4 bpp, UNORM/sRGB. Os bytes comprimidos são preservados numa área da própria alocação; a GPU os decodifica depois das cópias, inclusive dados produzidos na GPU. Views amostram RGBA8. | R2: quatro variantes aprovadas nos fixtures, com sete mipmaps, duas camadas, cópia entre imagens, readback e guardas. Referência PowerVR: 480 casos/186.660 pixels no PC; cópias: 168 casos no PC. Não cobre todos os usos possíveis. |
| Lentidão | Exportação assíncrona do sync-file evita aguardar a conclusão e serializar toda apresentação. | A Compat 6 anterior saiu do patamar de 48 FPS, mas o Faux ainda calculou 15% pior que o stock nas cenas comparáveis. A R2 não tem benchmark nem ganho de Ghost medido. O objetivo de desempenho continua pendente. |

PVRTC1 aceita imagens 2D optimal, mipmaps, arrays/cubes e usos sampled/transfer. Não oferece storage ao aplicativo, attachment, host copy, sparse, importação externa, mutable views ou tiling linear. PVRTC2 continua sem suporte. Em configurações que exponham uma queue SDMA dedicada, o recurso fica indisponível, pois o decoder requer compute. Aumento da memória e custo de decodificação são reais; esta implementação não é uma promessa de maior FPS.

O shader preserva os endpoints, modulação, punch-through alpha, interpolação, ordem Morton e o mínimo de duas palavras por dimensão de PVRTC1. As fontes primárias são a [especificação Khronos de PVRTC](https://github.com/KhronosGroup/DataFormat/blob/main/pvrtc.txt) e o [decoder de referência PowerVR](https://github.com/powervr-graphics/Native_SDK/tree/63f0098acdc11ec9a072c30000d2fa670a955bee/framework/PVRCore/texture). A licença MIT da Imagination acompanha o patch e os metadados do pacote.

O cache de pipelines recebe a identidade adicional `quasar-format-abi-pvrtc1-rgb32-v1`: os identificadores internos de formatos mudaram. A primeira abertura pode recompilar shaders. As quatro extensões privadas mantêm a ABI 1. Não foram alterados clocks, limites térmicos, swap ou DLLs do Wine.

## O que a lista do relatório não permite concluir

O JSON original contém 204 conjuntos de flags de formatos e 57 entradas sem sampling optimal. Ele não contém 57 testes de execução de formatos que falharam. `coverage.json` classifica cada uma dessas entradas e conserva as 64 features “untested”. Esses estados só se tornam “pass” quando uma verificação real é executada pelo aplicativo.

As 17 features marcadas unsupported no relatório original continuam sem implementação nesta revisão:

- sparse residency com 2, 4, 8 e 16 amostras;
- rasterization stream dinâmico e tamanho extra de sobre-estimação;
- blend avançado dinâmico;
- W scaling e viewport swizzle dinâmicos;
- coverage-to-color, coverage modulation, suas tabelas e coverage reduction;
- representative fragment test e shading-rate image no modelo NV.

Esses caminhos são opcionais e não eram a falha de oclusão que impedia a classificação de Switch/DX9–11. Alguns têm alternativas em outras extensões, que não são equivalentes de API. Não foi implementado um backend para eles. D24 também permanece desativado como na base upstream; nenhuma precisão/formato foi anunciado sem um caminho correspondente.

## Reprodução no PC

1. Aplicar a série de `profile.json` à base registrada. `prepare-quasar4-compat6.py` verifica o replay completo e os hashes das fontes.
2. Executar `test-compat5-host.py`, `test-taskmesh-count-host.py`, `test-rgb-components-host.py` e `test-pvrtc1-host.py` com o diretório Mesa como argumento.
3. Executar `build-compat6-candidate.py SOURCE BUILD`, e depois `package-compat6-candidate.py SOURCE BUILD`.

O ZIP contém somente `meta.json` e `vulkan.quasar.so` na raiz, no formato AdrenoTools. Selecionar a nova versão no gerenciador de drivers e reabrir o contêiner. As variáveis existentes do contêiner não precisam ser substituídas.

O ZIP R2 contém somente `meta.json` e `vulkan.quasar.so` na raiz. Está em Download no PC e no celular, com SHA256 `832b14fe80572fdbf318164b3819e362bbc095bbd1a57ee5b22fd2022925010d`. O contêiner 1 foi atualizado de Quasar 4 Throughput 4 para Quasar 4 Compat 6 R2, preservando as demais opções e um backup da configuração.

As candidatas anteriores incrementaram os contadores GHG_S e GTO_S de zero para dois durante a investigação de mesh indireto. Os testes direcionados da biblioteca R2 mantiveram ambos em dois. Os logs dos experimentos rejeitados foram preservados; não houve sessão inteira sem falhas. A tentativa de ampliar apenas os bits do pacote indireto foi rejeitada e revertida.

Pendências: artefatos da cena completa, velocidade e frametime, BC5/BC7 no caminho novo, stress/memória, task/gang no SGPU, apresentação compartilhada pública, enumeração R2 no Wine e ampliação dos casos de mesh/PVRTC. A tela preta da rodada automática não foi isolada; as cenas abertas manualmente mostraram imagem, com artefatos no Quasar. Não confundir extensão enumerada ou sonda aprovada com compatibilidade total.
