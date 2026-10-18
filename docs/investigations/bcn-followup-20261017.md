# BCn: decoder direto, BC7 paralelo e preparação a frio

Trabalho experimental de 17/10/2026, a partir dos dois relatórios anteriores. O pedido posterior priorizou BC7. Os testes usam o SM-S926B, serial [DEVICE_SERIAL], conectado por ADB Wi-Fi enquanto carrega. As primeiras rodadas respeitaram o limite então vigente de 45 °C na bateria; o usuário posteriormente retirou permanentemente a pausa por temperatura. Os runners foram atualizados, preservando as leituras para análise. Não foram executados jogos nem alterada a configuração dos aplicativos.

## BC7 que já executou no aparelho

O encoder foi separado em dois shaders. Os modos BC7 4, 5 e 6 usam 16 threads por bloco, compartilhando os endpoints e os índices na memória local do workgroup. Outro shader trata os blocos com duas ou três partições. Ele aproveita a estrutura do BC7 original e testa duas correspondências de partição. Não existe buffer global adicional entre as duas passagens.

Os shaders estão em `quasar/tests/graphics/scenes/bc7-astc-cooperative.comp` e `bc7-astc-multipart.comp`. O modelo comum está em `bc7-astc-structure.h`; o gerador das correspondências e das tabelas de quantização é `quasar/scripts/generate-bc7-astc-structure.py`. A representação final continua sendo ASTC 4×4, com 16 bytes por bloco.

Seis streams gerados na GPU foram idênticos, byte por byte, ao modelo C++: BC7 linear e sRGB, aleatório em 128×128 e 257×129, e suave em 128×128. O decoder oficial Arm astcenc 5.7.0 é o oráculo independente. Os seis casos não violaram os guards de memória. Evidência: `artifacts/bcn-followup-20261017/bc7-gpu-host-parity.json` e `bc7-cooperative04/results.json`.

Conversão preparada de 512×512, mediana de três processos, incluindo a cópia do buffer de saída para a imagem ASTC:

| Caminho | Encoder anterior | Encoder paralelo |
|---|---:|---:|
| BC7 linear, mistura dos oito modos | 34,560391 ms | 8,962954 ms |
| BC7 sRGB, mistura dos oito modos | 34,451802 ms | 9,154580 ms |

As frequências não foram fixadas; o anterior variou de 20,46 a 34,73 ms no linear e de 19,44 a 35,01 ms no sRGB. O paralelo variou de 8,60 a 9,52 ms e de 8,53 a 9,17 ms. O paralelo foi medido antes da repetição do anterior. Esses valores caracterizam o benchmark, sem estabelecer ganho de FPS em jogos. Evidência: `bc7-device01/results.json` e `bc7-baseline01/results.json`.

A bateria chegou a 40,1 °C nessa comparação. GHG_S/GTO_S permaneceram em 5; GPF_S/GCF_S/GRH_S/GRF_S permaneceram em zero.

## Qualidade ainda impede uso geral

No corpus aleatório linear, o erro médio RGB caiu de aproximadamente 9,1 para 6,2 níveis. As inversões de alfa no corte 0,5 caíram de 51 para zero em 128×128 e de 93 para zero em 257×129. Os extremos de alfa 0 e 255 foram preservados nesses testes. No padrão suave, o maior erro caiu de sete para cinco níveis.

Isso não resolve todo o alfa: no aleatório de 257×129 ainda há 200 diferenças no corte 0,25, 170 no corte 0,75 e diferenças nos demais cortes inspecionados. A comparação sRGB possui números ligeiramente diferentes. O JSON registra separadamente os cortes 1/255, 0,1, 0,25, 0,5, 0,75, 0,9 e 254/255.

Também permanecem desvios RGB muito grandes em blocos isolados: até 251 níveis no corpus linear maior. O erro médio menor não torna esse encoder aceitável como caminho geral. O gerador encontra correspondência exata para somente 11 das 64 partições BC7 de três subconjuntos; as demais exigem aproximação da distribuição espacial. A conversão também quantiza endpoints e pesos. O formato ASTC 4×4 não representa exatamente todo bloco BC7 apenas por ter o mesmo tamanho. O algoritmo de partições e a interpretação do formato foram conferidos com o [código oficial do Arm](https://github.com/ARM-software/astc-encoder/tree/5.7.0/Source) e com os decoders locais do Mesa.

Os resultados incluem métricas separadas por modo BC7. A medição adicional com imagens compostas apenas por modo 6, também em 512×512, produziu medianas linear de 11,662759 → 2,869502 ms e sRGB de 12,046216 → 2,274189 ms. Eram blocos de modo 6 com endpoints aleatórios, não apenas uma imagem de cor constante. A bateria chegou a 41 °C; os seis contadores de erro da GPU permaneceram iguais.

Nessas doze execuções o monitor de memória amostrou o contador da GPU do próprio processo a cada 5 ms, antes da alocação das texturas até o término da conversão. A base do contexto foi 946.176 bytes. O pico foi 3.231.744 bytes no anterior e 2.359.296 no paralelo em todas as repetições. A diferença acima da base foi 2.285.568 → 1.413.120 bytes. Os tamanhos dos recursos de textura eram iguais. Isso mostra redução no custo de preparação/execução desses shaders no harness; não mede a RAM total de um jogo nem identifica isoladamente qual alocação interna caiu. Evidência: `bc7-mode6-legacy/results.json` e `bc7-mode6-cooperative/results.json`.

## BC6H: próximo teste agora usa imagens diretamente

`quasar_bptc_decode.comp` recebeu a variante experimental `QBPTC_SPLIT`, que grava RG16F e R16F diretamente. O harness anterior escrevia buffers intermediários e depois copiava para imagens. O novo `vk-bcn-split-mips` compila o decoder real do driver e testa mipmaps até 1×1, tamanhos sem potência de dois, duas camadas, textureLod, leitura implícita, textureGrad, texelFetch e gather dos quatro componentes. Compara a saída com RGBA16F em capturas binárias.

O programa registra os bytes exigidos por cada recurso e amostra o contador de memória de GPU do processo a cada 5 ms, incluindo a preparação dos pipelines. É pico amostrado, não medição contínua de toda a RAM do sistema. Há 22 execuções planejadas, incluindo a cadeia completa de uma textura 4K e três repetições de desempenho. O campo `original_bytes` desse harness corresponde a imagens inteiras de blocos, uma imagem por nível; não é a alocação de uma imagem BC6H completa criada pelo runtime. As capturas anteriores permanecem em disco com sua identificação original.

O split ainda não foi integrado à leitura transparente dos shaders dos jogos. A economia teórica da representação convertida permanece 128 → 96 MiB por nível 4K; original mais convertido, 144 → 112 MiB.

As 22 execuções terminaram. As 1.024 comparações de capturas foram idênticas byte por byte: 224 para cada sinal em 65×33 e 288 para cada sinal em 257×129. Isso cobre os dois filtros, sete/nove níveis, duas camadas e as oito variantes de instruções/componentes. Os contadores de erro da GPU permaneceram iguais.

Medição em uma textura de 4096×4096, uma camada e cadeia completa de 13 níveis:

| Medida | RGBA16F | RG16F + R16F |
|---|---:|---:|
| Alocação da representação convertida | 170,6875 MiB | 128,0625 MiB |
| Recursos retidos, incluindo o carrier de origem | 192,0320 MiB | 149,4070 MiB |
| Pico amostrado no contador de GPU do processo | 214,8594 MiB | 172,2344 MiB |

O pico caiu 42,625 MiB. O harness grava direto nas imagens e não possui staging de saída; o upload de entrada entra no pico. Esses valores não significam que a imagem BC6H emulada e a leitura de aplicações já foram integradas.

Na conversão preparada de cadeias 512×512 com duas camadas, as medianas foram 3,284995 → 4,147461 ms no unsigned e 3,220464 → 4,000161 ms no signed: cerca de 25% de custo adicional de conversão. Nos draws de textureLod, as medianas de leitura não regrediram nesta medição; por exemplo, nearest unsigned foi 0,139860 → 0,072172 ms e linear foi 0,187206 → 0,088846 ms. Como o DVFS não foi controlado e o teste inclui framebuffer e rasterização, não se conclui que duas leituras serão mais rápidas em jogos. Evidência: `split-device01/results.json` e `split-device01/summary.json`.

## BC4: shader dedicado na compilação experimental

O caminho BC4 UNORM → BC3 agora seleciona programas próprios para imagem/buffer e 2D/3D. Eles copiam os dois words do bloco BC4 para o alfa BC3 e zeram os words da cor. Não carregam o decoder e o encoder BC7 usados no shader genérico. O SPIR-V de imagem caiu de 58.552 para 2.788 bytes. O codec também passou a ser uma constante de especialização realmente utilizada nos shaders de carrier e BC6H.

A compilação completa passou por 869 etapas. A biblioteca experimental tem SHA-256 `637a6e6903d722608f91ea28998f04e9a324372aa334df86f2b351c957cf3ff0`, build ID `e0e1e4c5990db5e9238d9450789eac7c5a9be394`, e está em `quasar/build-bcn-followup-20261017/vulkan.quasar.so`. Seu perfil deriva da versão 0.4.5 e identifica os quatro arquivos de runtime alterados. A validação no aparelho é separada.

Essa biblioteca não contém o encoder ASTC novo nem a leitura transparente do split. Nenhuma versão nova foi publicada. A biblioteca 0.4.5 entregue anteriormente conserva o SHA-256 `567e1ec60781aa8fb946c73397fe7b0ea6787ca5096c61853bcb9e70d2a94fcb`.

Os 24 controles focados na biblioteca experimental terminaram sem novos erros de GPU. Os seis testes de BC6H default, com os dois sinais em float/mip/volume, passaram. Nos seis cenários BC4 → BC3, os campos de comparação foram iguais aos da biblioteca anterior; ambos conservam a diferença de até dois níveis frente ao decoder CPU e, portanto, os testes estritos desse caminho continuam marcados FAIL. Não se contabilizam como passes de precisão.

A mediana da primeira preparação/upload BC4 → BC3 caiu de 2.449,405664 para 2,965820 ms, com cache de shaders em disco desativado. A conversão preparada permaneceu próxima: 0,037372 → 0,036188 ms. O ganho está na remoção da compilação desnecessária a frio. Não há economia de alocação final nesse caminho BC4: ambas as representações combinadas continuam em cerca de 24 MiB por nível 4K. Evidência: `runtime-controls01/results.json`.

## BC5 e EAC

O candidato BC5 ASTC testa cinco pesos com endpoints de oito bits e seis pesos com endpoints de seis bits. Reduziu o erro máximo aleatório de 36 para 24 níveis; nos blocos suaves preserva o resultado anterior através da seleção do caminho existente. As três capturas novas da GPU foram idênticas ao modelo C++ e decodificadas pelo oráculo independente Arm. A conversão preparada de 512×512 ficou mais lenta: mediana de 1,074595 → 1,447539 ms, aproximadamente 35% de custo adicional. O pico no contador de GPU foi igual, 2.359.296 bytes, nas três repetições de cada encoder. Ainda não foi aceito para uso geral. Evidência: `bc5-device-legacy/results.json` e `bc5-device-candidate/results.json`. EAC não está sendo desenvolvido nesta etapa.

## Fechamento desta rodada

Foram concluídos 94 processos de teste no aparelho, sem incremento em nenhum dos seis contadores de erro de GPU. O máximo de bateria registrado foi 41 °C. O agregado reproduzível está em `artifacts/bcn-followup-20261017/summary.json`, produzido por `quasar/scripts/summarize-bcn-followup.py`. Ele distingue os testes estritos que preservam uma falha antiga do BC4, as comparações de equivalência e os resultados de qualidade dos encoders com perdas.

A nova preferência de não pausar automaticamente por temperatura foi registrada no `AGENTS.md` da raiz e nos runners utilizados. As leituras continuam sendo gravadas. Não foram modificados os controles térmicos do Android/kernel.
