# Otimização do transcoder ASTC — 19/10/2026

O BC5 UNORM→ASTC 4×4 passa a trabalhar diretamente com as paletas BC5 e seus
seletores. O BC7→ASTC 8×8 reaproveita cálculos de endpoints e projeção.
Os testes no host mantêm os blocos comprimidos idênticos ao commit anterior
`f980d65bc3edb298ea19977b7da27bc22c250550`. A rodada foi feita **sem ADB**,
conforme solicitado. Não há medição de GPU ou jogo desta biblioteca.

## BC5: evitar recalcular a mesma paleta

Um bloco BC5 tem duas paletas de até oito valores e dezesseis seletores por
canal. O caminho anterior expandia primeiro os dezesseis texels para RGBA e
repetia a busca de pesos para cada ocorrência do mesmo valor. Agora:

- As duas paletas são decodificadas uma vez. Os seletores de bordas parciais
  repetem o último texel válido, preservando a regra anterior.
- Contagens por seletor usam máscaras de bits e `bitCount`, sem incrementar
  um array por índice variável. Isso permite ao compilador desenrolar os loops
  pequenos e eliminar parte dos arrays temporários.
- Para intervalos estreitos, o ajuste de endpoints considera cada entrada da
  paleta com sua frequência. Mantém quatro iterações, cinco níveis, aritmética
  inteira, arredondamento e desempate anteriores. Canais constantes pulam o ajuste.
- Para intervalos amplos, três comparações com os pontos médios substituem a
  busca de oito pesos por texel. Cada resultado é reutilizado pelos seletores.

Não se altera o formato ASTC, a quantidade de memória das imagens ou a
qualidade escolhida pelo encoder. O packer original de Lee Gao e seus créditos
permanecem; o novo ajuste é uma adaptação do mesmo algoritmo.

## BC7: reaproveitar cálculos sem mudar a escolha

A busca do primeiro extremo RGB também coleta os limites de alfa. A função
decodifica cada endpoint uma vez e conserva o valor ao trocar sua ordem.
A direção RGB, seu comprimento e o intervalo de alfa são calculados fora dos
dezesseis pontos da grade de pesos. Um teste barato de uniformidade retorna
diretamente o bloco ASTC de cor constante.

O unrolling é restrito a loops pequenos. Desenrolar os dezesseis pontos da
grade elevou o SPIR-V a 79.876 bytes na primeira tentativa; essa variante foi
descartada. O caminho final mantém a grade em loop. A primeira tentativa também
regredia em cores constantes; o teste de uniformidade corrige esse caso.

## Tempos medidos no host

Medianas de sete rodadas com ordem alternada, aquecimento e o mesmo conjunto
de blocos por par. Baseline e candidato ficam no mesmo executável, em unidades
de compilação separadas, sem LTO. Zig 0.15.2, C++17 `-O2`, Windows 11 x64,
processo fixado no processador lógico 2. Os tempos incluem a função de conversão
do bloco; não incluem upload, compilação do driver, filas ou execução na GPU.

| Corpus | Antes, ns/bloco | Depois, ns/bloco | Redução do tempo |
| --- | ---: | ---: | ---: |
| BC5 constante | 974,6 | 302,9 | 68,9% |
| BC5 intervalo estreito | 1.082,7 | 560,0 | 48,3% |
| BC5 intervalo amplo | 700,7 | 342,1 | 51,2% |
| BC5 canais mistos | 546,7 | 348,3 | 36,3% |
| BC5 aleatório | 687,7 | 356,3 | 48,2% |
| BC7 constante opaco | 109,0 | 100,9 | 7,4% |
| BC7 gradiente | 925,1 | 865,5 | 6,5% |
| BC7 gradiente com alfa | 973,8 | 944,7 | 3,0% |
| BC7 ruído | 979,0 | 912,3 | 6,8% |
| BC7 blocos dos oito modos | 1.002,0 | 947,8 | 5,4% |
| BC7 constante com alfa | 126,0 | 114,4 | 9,3% |
| BC7 quase uniforme | 950,2 | 952,8 | −0,3% |
| BC7 cores com distâncias empatadas | 937,1 | 931,9 | 0,6% |
| BC7 borda de alfa | 883,1 | 849,9 | 3,8% |

BC7 quase uniforme e cores empatadas ficaram praticamente empatados em tempo.
Há variação entre rodadas; esses números não são uma promessa de ganho de FPS
ou de velocidade de upload no Xclipse. O encoder de produção executa em compute.

## Correção e compilação

O [comparador](../../quasar/scripts/test-astc-optimization.py) recupera os
headers do commit anterior pelo Git e compara as implementações reais:

- **1.310.720 blocos BC5 idênticos**: todos os 65.536 pares de endpoints de
  um canal, com o segundo canal determinístico e todas as dezesseis dimensões
  parciais de 1×1 a 4×4; mais 262.144 blocos variados com bordas parciais.
- **65.792 blocos BC7 idênticos**: cores constantes, gradientes, ruído,
  oito modos BC7 válidos decodificados pelo Mesa, quase uniformes, empates e
  bordas de alfa; inclui 256 casos constantes percorrendo todos os alfas.
- O Arm astcenc 5.7.0 decodifica os atlas antes/depois: 2.560 blocos BC5 e
  4.608 BC7, com resultados iguais. O controle anterior de 512 blocos também
  passa, incluindo 256 constantes RGBA exatas.
- As oito compilações SPIR-V antes/depois, BC5/BC7 em 2D/3D, passam no
  `glslangValidator --spirv-val`. São compilação e validação estática, sem GPU.

O SPIR-V BC5 cai de **135.676 para 87.736 bytes** (−35,3%) e de 7.773 para
5.284 instruções estáticas. O BC7 sobe de **48.016 para 53.144 bytes** (+10,7%)
e de 2.763 para 3.044 instruções estáticas, com menos loops. Esses números não
representam instruções AMD, VGPRs, tempo de compilação ACO ou ocupação medidos.

O [perfil novo](../../quasar/radv-integration/vendored-mesa-astc-opt-20261019/source.json)
fixa 13.041 entradas, derivadas da r9: quatro arquivos de produção modificados
e três ferramentas adicionadas. A build Android fresca passa em 877 etapas;
os 30 outros shaders Quasar coincidem com r9, e os quatro ASTC gerados coincidem
com o SPIR-V validado. A biblioteca stripped tem 18.160.904 bytes, SHA-256
`be9474f98cf080e0bfdc4b9dc2e134dfbf9e9df5d18168c304b9960869a1de7a`.
As quatro exportações públicas coincidem. A
[evidência publicada](../../reports/astc-optimization-20261019/README.md)
registra as identidades; não há novo ZIP nesta rodada.

## Configuração, qualidade e cache

Os defaults continuam iguais: BC5 UNORM usa ASTC 4×4;
`QUASAR_BC7_ASTC_8X8=1` habilita o BC7 8×8 experimental, desligado por padrão.
BC5 SNORM, formatos alternativos e caminhos BC4/BC6H não recebem novo encoder.
Nenhuma variável adicional é necessária. Os buffers e o armazenamento das
imagens mantêm seus tamanhos; esta rodada reduz trabalho de conversão.

Saída idêntica preserva também as perdas anteriores. O controle BC7 antigo
continua com erro máximo 222/255 no ruído; o corpus ampliado contém casos com
erros ainda maiores. A opção 8×8 não se torna um caminho geral de alta qualidade.
Não se atribui correção de água, plantas ou caixas de texto de jogos a este teste.

Layouts, índices de programas, dispatch e barreiras permanecem iguais.
O cache em memória por programa/codec dura a vida do dispositivo Vulkan.
O cache persistente recebe o hash do conteúdo SPIR-V por
`vk_shader_module_hash` → `vk_pipeline_hash_shader_stage` →
`radv_compute_pipeline_hash`; shaders novos têm chaves diferentes. O perfil
herda a ABI e as tags de UUID existentes. Isso é revisão do código, sem teste
de reaproveitamento de cache no aparelho nesta rodada.

```powershell
python quasar/scripts/test-astc-optimization.py --baseline-ref f980d65bc3edb298ea19977b7da27bc22c250550 --zig <zig.exe> --astcenc <astcenc.exe> --glslang <glslangValidator.exe> --cpu 2 --output <diretorio-novo>
python quasar/scripts/mesa-source.py --profile quasar/radv-integration/vendored-mesa-astc-opt-20261019/source.json
```

`--cpu` fixa afinidade no Windows; pode ser omitido para execução sem afinidade.
Os relatórios registram hashes dos fontes, ferramentas, executável e bitstreams.

## Entrega posterior solicitada

O [ZIP ASTC Otimizado Experimental](../../packages/quasar940-adrenotools/quasar4-astc-opt-20261019/README.md)
foi colocado em Downloads do computador após a rodada de análise acima,
usando a mesma biblioteca `be9474f9…`. Inclui TXT, licenças, perfil e evidência
host. Essa entrega não acrescenta validação no aparelho e não usa ADB.
