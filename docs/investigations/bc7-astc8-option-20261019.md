# BC7 → ASTC 8×8 opcional — 19/10/2026

O fonte atual acrescenta **`QUASAR_BC7_ASTC_8X8=1`**, desligado por padrão.
O candidato deriva da r7 e não está no ZIP MM Memory r2 já entregue.
[Perfil de fonte](../../quasar/radv-integration/vendored-mesa-bc7-astc8-20261019/source.json),
[evidência](../../reports/bc7-astc8-20261019/README.md).

```ini
QUASAR_BC7_ASTC_8X8=1
```

Configure no ambiente do processo do jogo e reabra o jogo. Com `=0` ou sem a
variável e sem propriedade Android herdada, permanece o caminho anterior:
RGBA8 nos modos 0/1 e os seletores existentes no modo 2. Não há ativação por
nome de executável nem mudança global dos padrões.

## Seleção e representação

A opção cobre BC7 UNORM e sRGB, imagens 2D/arrays e volumes 3D no Xclipse 940,
quando ASTC 8×8 nativo está disponível. Imagens 1D mantêm o caminho anterior.
Sem suporte ASTC nativo, o driver também mantém o caminho anterior.

Quando ativa, tem precedência sobre a escolha BC7 do modo 0/1/2 e sobre
`RADV_XCLIPSE_BC7SRGB_RGBA8`. O alias BC7→BC3 não é usado nessa representação.
BC4, BC5 e BC6H mantêm seus seletores. Para voltar à configuração anterior,
remova a variável ou use `QUASAR_BC7_ASTC_8X8=0` no processo reiniciado.

Quatro blocos BC7 de 4×4 alimentam um bloco ASTC de 8×8. O original permanece
em um plano separado, preservando as cópias dos blocos BC7. A conversão ocorre
nos uploads/cópias. O shader usa decodificação BC7 cooperativa, uma grade de
pesos 4×4 interpolada para os 64 texels e um plano independente para alfa
quando necessário. Cores constantes usam o bloco ASTC de cor constante.
Os [formatos ASTC](https://github.com/ARM-software/astc-encoder/blob/main/Docs/FormatOverview.md)
permitem essa separação entre footprint e grade de pesos; 8×8 usa 2 bits/texel.

Uma atualização BC7 de 4×4 pode atingir apenas um quarto do destino. O driver
expande a região até os limites do bloco ASTC e relê os blocos originais
vizinhos. Há sincronização entre essas conversões, repetição dos texels na
borda e tratamento dos tamanhos próprios de cada mipmap. As views mutáveis
preservam ASTC 8×8 ao alternar entre UNORM e sRGB.

O UUID de cache padrão permanece igual ao da r7. Com a opção ligada, recebe
um identificador separado; os dois programas meta novos são acrescentados
sem mudar os índices anteriores.

## Memória medida no aparelho

Consultas `vkGetImageMemoryRequirements` no SM-S926B, para BC7 UNORM e sRGB:

| Imagem 4096² | Original + RGBA8 | Original + ASTC 8×8 |
| --- | ---: | ---: |
| Um nível | 80 MiB | 20 MiB |
| 13 mipmaps | 106,75 MiB | 26,75 MiB |

Isso mede o requisito da imagem com alinhamento e os dois planos. Não mede
RSS do jogo, memória total do processo ou pico de compilação/conversão.

## Validação e qualidade

O [teste host](../../quasar/scripts/test-bc7-astc8-host.py) decodifica os blocos
com o `astcenc` oficial da Arm: 256 blocos de cores constantes exatos,
128 blocos de gradientes com erro máximo de 4/255 e 128 blocos aleatórios
com erro máximo de 222/255 e médio de aproximadamente 54,74/255 por componente.
O padrão aleatório demonstra que essa codificação rápida perde bastante qualidade.

No binário final, 17 casos GPU de BC7 concordam com o encoder host + decoder
Arm em até 1/255. Incluem bordas, mipmaps, uploads de vários níveis, arrays,
volumes, cópias por imagem/blocos, várias regiões e cinco atualizações de
4×4 em blocos ASTC compartilhados. Fixtures BC7 dos oito modos exercitam
UNORM, sRGB e views com o formato de cor alternado.

Os controles adicionais verificam precedência sobre modo 2/alias, BC5
preservado e fallback sem ASTC nativo. Oito pares com a opção desligada
reproduzem exatamente os pixels, o estado CPU e os requisitos da r7.
Os seis contadores GPU permanecem zerados. Temperaturas são registradas
sem pausa automática; os controles térmicos Android são preservados.

O resultado contra o Arm confirma a implementação dessa codificação com
perdas. As reprovações contra a textura original continuam registradas como
FAIL; elas não são convertidas em PASS por concordarem com o ASTC esperado.
Testes de jogos, qualidade visual por conteúdo, FPS e tempos de upload em
regime estável continuam pendentes. A opção permanece experimental.

## Compilação e reprodução

O [perfil](../../quasar/radv-integration/vendored-mesa-bc7-astc8-20261019/source.json)
fixa 13.036 entradas, com sete arquivos de produção alterados e dois novos
em relação à r7. Use o comando de build de [BUILDING](../../quasar/BUILDING.md)
com esse perfil explícito. O [runner](../../quasar/scripts/run-bc7-astc8-device.py)
exige sessão nova, driver r7 de referência e os hashes dos probes. Os
manifestos do relatório identificam os artefatos finais; as tentativas
anteriores à correção sRGB são registradas separadamente.
