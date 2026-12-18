# Galaxy A55, Resident Evil Village, Quasar AP

## Observações

O log `machlator_20261215_163827.log` registra a execução de Quasar 0.4.9AP no Xclipse 530 e encerramento normal. A captura enviada mostra superfícies triangulares grandes na cena de abertura. A imagem isolada não identifica a textura, o material ou o passe responsável.

O driver registrou aproximadamente 2.740 MiB alocados, com pico de 2.756 MiB. O processo registrou cerca de 354 MiB de RSS e 1.326 MiB em swap. A redução de alocação é consistente com a melhora relatada no carregamento. A pressão de memória ainda merece acompanhamento em sessões longas.

Nos intervalos registrados, o Machlator relatou cerca de 26 FPS, 36–38 ms de GPU por quadro e 95–98% de ocupação. Há milhares de draws indiretos por quadro. O log também registra compilações de pipelines em segundo plano e duas razões de fallback de AIR. Esses dados não identificam qual shader ou operação domina o custo da cena problemática.

## Verificações de host

`quasar/scripts/test-bc7-mesa-reference.py` compara os três caminhos de decodificação BC7 do Quasar com o decodificador BPTC da Mesa. O teste executado usou 80.000 blocos sintéticos, 10.000 por modo, totalizando 1.280.000 texels. Houve zero divergências nos oito modos.

Para repetir com Zig instalado, execute `py -3 quasar/scripts/test-bc7-mesa-reference.py --zig <caminho-do-zig> --output <diretório-de-saída>`.

Também foi feita uma comparação exploratória da recodificação ASTC 4x4 com o decodificador independente Arm astcenc. Os dados sintéticos não reproduziram uma perda significativa de alpha no limiar de 128. Houve perda de cor decorrente da recodificação. Um codificador alternativo avaliado teve maior erro médio de cor nesse conjunto e não foi adotado. Os testes não medem a amostragem ou os layouts reais no Xclipse 530.

## Limites e próxima verificação

Ainda não há captura do draw defeituoso com os recursos e os estados vinculados, nem teste no A55 nesta revisão. Para localizar a falha, comparar a mesma cena com o caminho BC7 ASTC da AP habilitado e desabilitado pode separar problemas associados à recodificação. O caminho desabilitado pode consumir mais RAM. Para desempenho, medir tempos por passe e por dispatch na mesma cena, incluindo uma execução com cache aquecido, ajudaria a separar custo de shaders, cópias e compilação.

Nenhuma correção visual ou ganho de FPS foi validado nesta revisão. O resultado de host limita a investigação à decodificação BC7 em software e não cobre a escrita ASTC, os descritores, os mipmaps ou o uso dos recursos pelo jogo na GPU.
