# Quasar v0.3.6 — compute

O patch 0040 eleva de 128 para 256 o limite agressivo de desenrolamento de loops NIR somente no estágio compute da Xclipse 940. O limite normal continua em 32. Estágios gráficos e outras famílias de GPU preservam o limite agressivo anterior. Os passes e critérios do compilador Mesa continuam determinando quais loops são desenrolados.

| Cálculo de velocidades N-body | v0.3.5 | v0.3.6 | Redução do tempo de GPU |
| --- | ---: | ---: | ---: |
| 18.432 partículas, grupo 256, shared 1024 | 2,341 ms | 1,979 ms | 15,4% |
| 36.864 partículas, grupo 256, shared 1024 | 9,132 ms | 7,485 ms | 18,0% |

Medianas de três execuções por versão, sete amostras após aquecimento, com 32 dispatches dependentes por amostra e barreiras entre eles. O tempo foi dividido por 32. O cache de shaders foi desativado somente nesses processos de comparação. Frequências e política térmica do Android permaneceram sob controle do sistema. O grupo 128, cujo limite anterior já permitia o desenrolamento, variou aproximadamente 0,1% e é controle. Isso não mede o frame completo, FPS de jogo ou o resultado do aplicativo Faux.

A configuração grupo 256/shared 1024 foi conferida no código público do [Khronos Vulkan-Samples](https://github.com/KhronosGroup/Vulkan-Samples/blob/main/samples/api/compute_nbody/compute_nbody.cpp) e na leitura local de `ComputeNBody::prepare` do binário instalado. O shader original avança a leitura por shared e processa somente group elementos de cada bloco; a referência CPU reproduz exatamente esse subconjunto. Casos adicionais com shared igual a group cobrem a interação entre todas as partículas. Nesses controles, uma comparação mostrou cerca de 8,9% no caso normal e 0,9% no pesado; não são a alegação repetida de 15–18% acima. APK e shaders extraídos permanecem locais.

O salt do cache passa a `quasar-compute-unroll-abi-v5`. O probe confirmou UUIDs diferentes: `56028febab77aba6e1f8b4a7800a2d0f` na v0.3.5 e `970162cdf90ecf2b544b73025a4a6f07` nesta biblioteca. A identidade impede reutilizar os shaders compilados com a política anterior.

Passaram 15 registros do binário final, incluindo conferências de compute contra CPU, oito casos de resolve OIT com listas uniformes/divergentes, HDR/MRT/blur, 11 casos de limpeza, desenhos completos/parciais e 16 frames BufferQueue GPU-only. O registro de UUID apenas consulta o dispositivo físico e não submete trabalho. Contadores de falha permaneceram estáveis. As tentativas com wave32, escalonamento ILP desligado, arrays OIT em scratch e aumento do limite de seleção no fragment shader não foram incorporadas: houve regressão ou ausência de ganho consistente.

[Perfil e hashes](profile.json), [evidências](../../../data/devices/SM-S926B/2026-10-15-compute-performance/README.md). São 40 patches, 156 entradas de fonte e 65 inputs externos. Prepare a fonte conforme o perfil e use `build-radv-android.ps1 -SourceProfile profile.json -RadvBuildId 4db399c90940ffef1f5b2f51acdbdf97a210d715`. A base permanece Mesa 26.3.0-devel, `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`; a árvore `mesa/` incompleta e a migração BCn não participam desta build. A biblioteca sem strip foi preservada e sua versão com strip corresponde exatamente ao binário testado.

Não houve alteração ou operação do Faux, de rotação, clocks, resolução ou política térmica. Faux v0.3.6, jogos, CTS e scanout físico permanecem sem validação. Nenhum ganho novo de OIT ou de FPS total é afirmado.
