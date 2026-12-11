# Quasar v0.4.9c no Xclipse 940

A v0.4.9c continua a revisão da [v0.4.9b](quasar-v049b-jimvulkan.md) com a
mesma base Mesa `327149eb7eb`. A referência técnica é o
[commit 1fb017bd do JimVulkan](https://github.com/JimVulkan/radv-xclipse/commit/1fb017bd6fd0509b82f08463b89b53d05409b35f).
`QUASAR_RAM=0` conserva o perfil de memória da v0.4.8. `QUASAR_RAM=1` seleciona
o perfil de texturas e heap da v0.4.9 para RE9.

| Mudança | Efeito no Xclipse 940 |
| --- | --- |
| FP64 em ACO | Usa inteiros para divisão e FMA IEEE 754. A raiz e as operações básicas reutilizam a biblioteca SoftFloat do Mesa. RCP e RSQ passam por divisão e raiz em software. `RADV_XCLIPSE_SOFT_FP64=0` restaura o caminho anterior. |
| MinLOD da vista | `RADV_XCLIPSE_MINLOD=1` amplia o clamp para amostras implícitas, com bias, derivadas ou LOD explícito, além de mascarar fetches abaixo do mínimo. As texturas precisam ter descritores uniformes nos caminhos tratados. |
| Redução min/max e filtragem 3D em shader | `RADV_XCLIPSE_MINMAX=1` combina texels vizinhos pelo mínimo ou máximo. `RADV_XCLIPSE_FILTER3D=1` interpola no volume. Ambos usam os níveis de mipmap e o modo de borda do sampler. Os caminhos novos atendem texturas normalizadas 1D/2D/3D sem comparação de profundidade, acessos sparse ou taps anisotrópicos. |
| Formatos lineares | `RADV_XCLIPSE_LINEAR_FORMATS=1` habilita ASTC nativo, ETC2/EAC e BC1–3 em layout linear. As variantes YCbCr 4:2:2 de 8 bits usam descritores com R/B trocados e um bloco de 32 bits por par de pixels. Quando o dispositivo expõe host image copy, a cópia usa a representação em blocos. |
| Vistas de volumes | `RADV_XCLIPSE_2D_VIEW_OF_3D=1` habilita a amostragem de vistas 2D compatíveis, com o descritor apontando para a fatia selecionada. |
| Cache e hazards no ACO | Loads coerentes usam DLC para observar escritas entre arrays. `RADV_XCLIPSE_DLC=0` permite comparar com a política anterior. O ACO aguarda leituras pendentes de `EXEC` antes de uma escrita VALU conflitante. A chave do cache inclui as novas opções de compilação. |
| Queries NGG | O 940 já gravava contadores em memória. A cópia do resultado agora faz writeback do L2 antes da leitura pelo processador de comandos. O endereço do buffer primário sobrevive à invalidação de estado após comandos secundários. |
| Prefetch | O bind consulta a política de prefetch antes de marcar o trabalho para emissão. O prefetch do 940 continua desativado por padrão e pode ser ativado com `RADV_XCLIPSE_PREFETCH=1`. |

O Quasar já atende imagens **ótimas** RGB96 com backing RGBA128. Uma imagem
auxiliar para **amostrar RGB96 linear** ainda precisa lidar com escritas por
memória mapeada e cópias parciais. Esse recurso segue pendente. O caminho de
min/max por shader também deixa para validação futura cubos, sombras,
anisotropia e descritores divergentes. Queries NGG herdadas por buffers
secundários ainda precisam de um teste em aparelho. O unroll exato ajustado para o 530, o
FP16 escalar para o 960 e os workarounds de gralloc de outros modelos estão
fora deste recorte.

## Validação

A divisão e a FMA em GLSL passaram por 503.456 comparações de resultado no
host contra a divisão nativa e `std::fma`, incluindo subnormais, zeros com
sinal, infinitos e NaNs. Os pontos de entrada da biblioteca SPIR-V foram
verificados. A compilação Android arm64 API 34 com ThinLTO completou 890 alvos.
O ZIP passou nas verificações de CRC, esquema de `meta.json`, símbolos do ICD,
dependências e remoção da tabela de símbolos e das seções de depuração.
A validação em aparelho, as medições de FPS e a coleta de perfil PGO dependem
de um Xclipse 940 conectado via ADB.

- SHA-256 do ZIP `509ec22de39bda9d2cdaabd2f793849bc43d6465672d32a94da134839bfe2b23`
- SHA-256 de `vulkan.quasar.so` `3b6545e415cc6dfc6f5087a12d055c5cca562127a2a6f6c08987a10ceeb4d41c`

## Teste posterior no Galaxy S24+

O binário do ZIP foi carregado diretamente no SM-S926B com Android 17. A
consulta de capacidades passou. Um ciclo do teste de transferência e
amostragem de imagens passou em 64×64, 257×129, 1280×720 e 1920×1080,
sem pixels incorretos ou violações de guarda. O teste não passou pelo Wrapper.

Com `RADV_XCLIPSE_MINMAX=1`, o teste BC1 de redução mínima encerrou na
compilação ACO devido à instrução NIR `flrp`. Uma alteração local substituiu
essa instrução e permitiu a execução, mas a imagem resultante ainda apresentou
13.498 pixels incorretos de 16.384. O binário entregue continua contendo a
falha de compilação. A redução mínima sem a opção também divergiu nesse teste.

Um teste com `RADV_XCLIPSE_MINLOD=1` e a alteração local passou no mesmo
teste básico de imagem, que não verifica um mínimo de vista diferente de zero.
O binário local alterado tem SHA-256
`3a3ef3d0e10a57827fcc1cea8d3104513492e64499c9d4ee567c105ff8e501be`.
A temperatura da bateria estava em 38,2 °C no início da verificação e em
37,3 °C na leitura posterior. A validação específica de FP64, imagens lineares,
queries, jogos e PGO continua pendente.
