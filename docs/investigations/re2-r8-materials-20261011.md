# RE2: r8 e defeitos de materiais

Atualização posterior: os oito recursos auxiliares foram extraídos com o RE2 fechado. Máscaras de roupa/cabelo são BC4; ripple é BC7 de 32 camadas. Seus controles passaram na [revisão MAGELLAN](magellan-review-20261011.md). O cache real coletado contém 6.391 entradas tipo 2, sem SPIR-V standalone extraído. O relato abaixo preserva a etapa anterior.

A r8 foi instalada e confirmada no processo DX12 em 11/10/2026. O usuário
confirmou que os defeitos da roupa, cabelo e plantas continuaram iguais.
O ganho do encoder nas amostras isoladas não corrigiu esses defeitos na
partida. Este documento não classifica a r8 como correção ingame concluída.

## Capturas da partida

Evidência local em `quasar/build-re2-r8-20261010/final/runtime-b/`:

- `screen.png`: rua chuvosa junto ao fogo; roupa com manchas/partes que
  parecem transparentes, cabelo irregular. HUD 47,7 FPS / 9,13 GB.
- `screen-user.png`: câmera acima do personagem, olhando para baixo;
  defeito da roupa mais evidente. HUD 44,0 FPS / 8,96 GB.
- `screen-user-2.png`: câmera abaixo, olhando para cima; roupa mais opaca.
  HUD 40,6 FPS / 8,98 GB.
- `screen-plants.png`: delegacia, plantas próximas à câmera. Folhas
  aparecem como superfícies inteiras com bordas de geometria, sem o recorte
  esperado. HUD 31,7 FPS / 9,32 GB.

O usuário relatou que a roupa seca na delegacia deixou de parecer
transparente e ficou opaca. A variação com ângulo e estado molhado é uma
pista para o caminho de material/reflexos. A falha das plantas em interior
mostra que chuva não explica todos os sintomas. Não há captura dos shaders
e descritores efetivamente usados que demonstre uma causa comum.

Os mapas ATOS das amostras extraídas são BC1 UNORM e contêm dados de
material nos canais RGB; alpha 255 nesses arquivos não prova que a máscara
de recorte esteja correta no shader. BC1 isolado foi byte-idêntico ao
Samsung. Isso não valida os bindings e todas as operações da partida.

## Controles do encoder

O binário carregado tem SHA256
`0d0210db5ac9dadba3bdc608be3b6fb6c78cbc969452e3e48eaa24c0455ef82c`.
O patch 0057 mantém BC1–BC3 e BC5; melhora a aproximação BC7→ASTC com
partições e componentes independentes. Nos 30 casos reais, os blocos ASTC
decodificados pela GPU coincidiram com a referência Arm dentro de 1/255.
Nos mipmaps principais de normal/roughness, pixels com algum erro maior
que 16/255 caíram de 355.027 para 22.678 no cabelo, de 250.371 para 105.371
na roupa pl0005 e de 174.644 para 37.486 na planta sm10_001.

Ainda existem perdas grandes em alguns pixels. O tempo quente de upload
512² aumentou: cabelo 5,414→9,558 ms, roupa 6,935→10,907 ms e planta
6,940→12,604 ms. Estas medições isoladas não medem FPS da partida. O tamanho
de ASTC 4×4 não mudou entre r7 e r8, portanto não há ganho adicional de RAM
devido apenas ao novo encoder.

## Configuração e próximo controle

Foi copiado o `re2_config.ini` atual de DX12 sem alterar o jogo. Ele possui
um único `[RenderConfig]`, com `PCReflection=1`, `PCSSSS=1`,
`PCGIReflection=1` e `PCRaytracingReflection=1`. Os valores foram registrados
sem inferir que 1 significa ativo em todos esses enums. Configurações
antigas de DX11 com centenas de chaves duplicadas não são evidência dos
ajustes atuais de DX12.

O controle preparado acrescenta somente `RADV_XCLIPSE_BC7_ASTC=0` ao
atalho DX12, preservando r8, BC1–BC3, BC5, gráficos, áudio/FEX e controles.
Ele usa o fallback RGBA8 validado para BC7 e precisa de uma abertura manual
nova para valer. O processo já aberto continua com ASTC. A configuração
anterior tem backup persistente; esse override é diagnóstico temporário.
O teste foi executado na partida: PID 11097 confirmou
`RADV_XCLIPSE_BC7_ASTC=0`, r8 carregada e ausência da camada BCn do Winlator.
`runtime-fallback/screen-user.png` registra a mesma rua junto ao fogo, com
a roupa ainda defeituosa. HUD 21,6 FPS / 9,02 GB; é uma captura pontual,
sem controle térmico/temporal para concluir uma regressão de FPS. Essa
observação demonstra que a conversão BC7→ASTC não é necessária para o
sintoma da roupa. Não exclui outras falhas de sampling, BCn, shaders ou
renderização. As plantas ainda não foram comparadas neste controle.

O override diagnóstico foi retirado do atalho para a próxima abertura.
O atalho restaurado foi comparado byte a byte com o backup anterior ao
teste. A partida aberta não foi encerrada nem alterada.

## Trabalho preparado sem GPU

Os MDF extraídos associam `pl0005_Body_Mat` a um `Rec_Rain_WetMask`
específico da roupa e um `Rec_Rain_WaterRiple` com nome `Array_NRMR`.
O cabelo usa outro `Rain_WetMask`; o material da planta também declara
recursos auxiliares de chuva. Esses bindings são declarações do material,
sem confirmar quais recursos estavam ativos nos draws capturados.

Nos índices PAK já copiados foram localizados oito recursos auxiliares
incluindo arquivos de streaming, com aproximadamente 1,9 MB comprimidos.
Os payloads ainda não foram extraídos: o ADB foi desconectado quando o
usuário colocou o celular para carregar e esfriar. Não foi atribuído um
formato BCn a esses mapas apenas por seus nomes.

Foi preparado `capture-re2-shader-cache.sh` para copiar o cache existente
sem apagar ou invalidar o original, e `extract-vkd3d-stream-shaders.py`
para extrair seus shaders SPIR-V. O leitor aceita apenas o layout VKS4
verificado no código do vkd3d-proton 2.8, valida checksums e limites e
registra explicitamente uma cauda incompleta. Uma fixture gerada pelas
funções C originais de varint/checksum foi lida byte a byte corretamente;
payload corrompido foi recusado, e arquivo truncado foi marcado incompleto.
Não houve execução na GPU nem leitura do cache real do jogo neste controle.

Referências do layout:
[cache.c do vkd3d-proton 2.8](https://github.com/HansKristian-Work/vkd3d-proton/blob/v2.8/libs/vkd3d/cache.c),
[hashmap.h](https://github.com/HansKristian-Work/vkd3d-proton/blob/v2.8/include/private/hashmap.h).
Resultados host em `final/cache-reader-control/results.json`.

[Amostras reais e bindings MDF](re2-real-bcn-samples-20261010.md).
