# Mesa/BCn/runtime — Xclipse 940, 15/10/2026

Driver validado: `328115ded14b163d6ab64e42c0dfb46704e7b0472c1cff543b4f5a068f554389`. Base Mesa `3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf`, versão nominal 26.3.0-devel. [Fonte e reprodução](../../../../quasar/radv-integration/vendored-mesa-20261015/README.md).

[Entrega conferida](public/deployment.json): ZIP no Download, novo driver instalado e selecionado no contêiner, configuração anterior guardada e cache FEX explícito. VKD3D 3.0.1 ARM64EC instalado lado a lado; a seleção ativa permanece 2.8. A consulta direta do Wine retornou 10.0.

## Correção

O [resultado nativo](public/native-results.json) reúne 158 registros aprovados do hash final, com contadores de falha estáveis e sem rodada Faux concorrente. Inclui a matriz de 120 casos BCn, 18 cópias de imagem pelo Wrapper instalado e 13 registros gerais. Há controles adicionais, por isso a soma das três baterias não é o número total de registros.

- BC4/BC5 próprios: UNORM/SNORM, dimensões parciais, padding, mips, camadas, volume 3D, swizzle, cópia de imagem e blocos, múltiplas regiões e preservação de estado. Cópias pelas entradas Vulkan core e KHR, com controles legacy.
- BC6H/BC7 de referência: pixels comparados com o decoder CPU. O ensaio float BC6H confere valores acima de 1 e negativos; nos padrões usados, diferença float máxima zero.
- BC1–BC3 nativos: os casos sRGB foram comparados com o stock, pixel por pixel, sem tolerância. O stock apresenta a mesma divergência frente à referência CPU em certos padrões sRGB; a reprovação desse oracle não foi atribuída ao Quasar.
- Wave32/wave64, índices de shuffle variáveis e máscaras divergentes: seis casos em cada política. O driver anterior também passou; não houve reprodução de um defeito geral de permlane64 na 940. O fallback fica opt-in.
- Arrays compartilhados/privados, desenho, clear, HDR, OIT, render passes e apresentação GPU-only. O N-body pesado isolado ficou em 9,104 ms nesta rodada, próximo da mediana anterior de 9,110 ms; não se atribui novo ganho a essa diferença.

Os registros públicos são derivados dos JSONs/logs locais: preservam seus hashes, identidades dos binários, temperaturas, configurações relevantes e linhas de resultado. Caminhos pessoais, serial ADB, configuração completa e dumps não são publicados. O empacotador verifica os originais locais contra esses hashes.

## Carriers comprimidos experimentais

Os [seis controles negativos](public/compressed-carriers.json) mantêm a tolerância original dos testes. BC4→BC3 atingiu diferença máxima de 2/255; BC5→EAC, 9/255; BC4/BC5 SNORM→EAC, 8/255. BC7→BC3 atingiu 163/255 e o caso sRGB 226/255 nos padrões sintéticos. Todos esses casos reprovam o oracle estrito; não são o modo padrão da entrega.

A integração inicial produzia zeros em EAC por ausência dos códigos de descritor 127–130. A correção recuperou os pixels, mas não tornou a recompressão exata. O swizzle de BC4 também foi condicionado ao carrier BC3. As falhas das builds intermediárias permaneceram locais e não contam como aprovação do hash final.

## Upload e desempenho

[Três pares por formato](public/upload-performance.json), alternando a ordem dos drivers na segunda rodada. Texturas sintéticas de 512×512, 64 uploads por intervalo de timestamps GPU, mesmos blocos e validação dos pixels/guards. Baseline: v0.3.7, SHA `889b1e439b69b3ac57f09bfae729c73d135c97f4be19ba935b92a96ac7e15c2d`.

| Formato exato | v0.3.7, mediana ms/upload | Nova build | Redução observada |
| --- | ---: | ---: | ---: |
| BC4 UNORM | 0,122599 | 0,107800 | 12,1% |
| BC5 UNORM | 0,243460 | 0,219309 | 9,9% |
| BC7 UNORM | 1,230707 | 0,467324 | 62,0% |

DVFS automático, sem controle ou imposição de clock. Houve variação entre rodadas, especialmente no BC4. Os números medem o conjunto upload/decode/barriers nessa carga; não isolam a autoria do shader, não representam FPS de jogo e não estabelecem superioridade em todo uso de BCn. Tempos de primeira compilação não foram usados como ganho de GPU.

## Build, origem e runtimes

[Build](public/build.json): compilação limpa concluída, 13.007 inputs conferidos, código/dados ELF iguais ao incremental testado; só a nota GNU build-id difere. Assertivas dos testes host ISA/opções habilitadas. Os UUIDs de cache diferem entre padrão, fallback wave64 e carriers comprimidos.

[Origem BCn](public/bcn-origin.json) registra arquivos emprestados do Jim, hashes originais e integrados. Não há reivindicação de “zero Jim”. [Inventário](public/runtime-inventory.json), [identidades upstream](public/upstream-runtimes.json) e [fontes selecionadas](public/runtime-sources.json) sustentam a [auditoria Box64/FEX/Proton/DXVK/VKD3D](../../../../docs/investigations/runtime-audit-20261015.md).

O laboratório Windows no Android não chegou ao probe: Wine recusou proteção executável para ntdll com EACCES. Isso não é reprovação de DX11/DX12. Jogos, CTS, defeitos de materiais do RE2, estabilidade prolongada e scanout físico não foram certificados. Nenhum APK, tela ou configuração do Faux foi alterado/operado para esta validação.
