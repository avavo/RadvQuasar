# Quasar: integração Xclipse 940 do commit 1fb017bd

Referência: JimVulkan/radv-xclipse, commit `1fb017bd6fd0509b82f08463b89b53d05409b35f`. Esta integração é uma adaptação à árvore do Quasar, não uma cópia integral do commit. As mudanças específicas de outras GPUs estão fora do escopo solicitado.

## Correções desta etapa

- Consultas NGG em comandos secundários usam uma área residente compartilhada com o comando principal. No Galaxy S24+, a consulta herdada retornou 16 primitivas como esperado; estatísticas e primitivas geradas em comandos principais também passaram.
- `RADV_XCLIPSE_RGB96_LINEAR=1` habilita amostragem experimental de imagens lineares RGB de 96 bits por cópia interna. No aparelho, passaram escritas da CPU, uploads da GPU, cópia parcial, limpeza, cópia do host e formatos float, inteiro com sinal e sem sinal em 2D. Os testes 1D de escrita da CPU e upload da GPU também passaram. Uma barreira global isolada após escrita da CPU falhou no teste: a amostra continuou com dados antigos. Não habilite essa opção para cargas que dependam desse padrão. Memória externa e filas de transferência ainda exigem validação.
- `RADV_XCLIPSE_MINLOD=1` corrige restrição do nível mínimo em amostras, incluindo cubos e comparações, e retorna zero para gather abaixo do nível válido. Foram testados casos de MinLOD 2D, cubo, gather e comparação de profundidade com LOD explícito e gradientes nulos. Descritores divergentes e outras operações ainda exigem cobertura específica.
- `RADV_XCLIPSE_MINMAX=1` corrige a redução min/max também em texturas cúbicas, inclusive na borda entre faces e com anisotropia habilitada. Os testes nesses pontos passaram. O teste de anisotropia cobre uma amostra específica e não valida toda a área anisotrópica.
- Gathers com deslocamento e LOD explícito ou bias são convertidos para a forma suportada pela GPU. Ambos passaram nos testes no Galaxy; antes da correção o compilador rejeitava o shader com LOD explícito.
- A redução min/max arredonda os pesos aos oito bits usados na seleção dos texels e trata coordenadas não normalizadas. Os dois lados do limiar e um caso intermediário não normalizado passaram no Galaxy.
- `RADV_XCLIPSE_FILTER3D=1` usa o filtro XY também no eixo Z; no aparelho a interpolação entre fatias verde e azul retornou `[0,128,128,255]`. As opções de imagem são experimentais e independentes de `QUASAR_RAM`.
- Com `RADV_XCLIPSE_LINEAR_FORMATS=1`, os dois formatos YCbCr 4:2:2 passaram com dados do host e upload GPU; BC1/2/3, ASTC 4x4, ETC2 e EAC lineares passaram nos testes dedicados. A vista 2D de volume também passou com sua opção própria.

Durante os testes após a reconexão, os contadores de falhas da GPU permaneceram em zero; a temperatura da bateria registrada foi de 32,7 a 39,9 °C e a zona térmica G3D registrou 45 °C. As medições não substituem testes em jogos nem comprovam todos os casos do commit de referência. Faltam testes mais amplos de concorrência entre filas, descritores divergentes, imagens esparsas, outras combinações de gather com offset, filtragem de sombras e jogos. Os testes de shader são reproduzíveis a partir dos probes em `quasar/tools` e dos shaders em `quasar/tests/graphics/scenes`.

## Tentativa para o travamento no RDR2

Em um travamento registrado na 0.4.9h, o kernel registrou uma escrita de 16 bytes bloqueada pela proteção S2MPU e depois timeout da fila gráfica do RDR2. Ainda não foi identificado qual alocação ou comando causou a escrita.

A 0.4.9i corrige uma falha independente identificada na troca de preâmbulos: caso a fila não fique ociosa após dez esperas, o driver informa dispositivo perdido e não libera os preâmbulos antigos nessa etapa. Não há evidência de que essa condição tenha ocorrido no travamento capturado; não é uma correção comprovada do RDR2. Testes normais de consulta herdada e scratch (65.536 threads) passaram no Galaxy; o ramo de timeout e uma sessão do jogo ainda precisam ser validados.

Para coletar evidência, `QUASAR_BO_TRACE=1` ou a propriedade Android `debug.quasar_bo_trace=1` registram no stderr criação e liberação de BOs e operações de mapeamento de memória da GPU, com PID, tempo monotônico, endereço virtual, tamanho e resultado. A opção fica desligada por padrão, pode gerar muitos logs e causar perda de desempenho. Endereços virtuais não são os endereços físicos informados pelo S2MPU; esses logs, sozinhos, não garantem a identificação da causa.
