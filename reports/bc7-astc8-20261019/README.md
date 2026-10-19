# BC7 ASTC 8×8 opcional — validação de 19/10/2026

**`QUASAR_BC7_ASTC_8X8=1`, desligado por padrão.**
[Funcionamento e limites](../../docs/investigations/bc7-astc8-option-20261019.md),
[pacote experimental e TXT](../../packages/quasar940-adrenotools/quasar4-bc7-astc8-20261019/README.md).

- [Resumo](summary.json), [41 processos do binário final](device.json), [logs](native-logs/README.md).
- [Decoder Arm/512 blocos host](host.json), [builds e reparos](build.json), [13.036 fontes verificadas](source-identity.json).
- [Identidade do pacote](package.json), [fixtures](fixtures.json).

Oito pares com o padrão desligado preservam os bytes e requisitos da r7.
Há 19 controles da opção/fallback; 17 comparam o resultado GPU ao encoder host
e ao decoder independente Arm, com erro máximo de 1/255 e zero componentes
fora da tolerância. Cobrem UNORM/sRGB, views mutáveis, oito modos BC7,
mips/batch, arrays, volumes, cópias e cinco atualizações 4×4 em blocos ASTC comuns.
Os seis controles de consulta verificam memória e UUID: padrão igual à r7,
opção ligada com UUID separado.

Contra o original, continuam **2 PASS/17 FAIL** nos controles da opção e
**6 PASS/2 FAIL por driver** nos pares de padrão. Isso preserva perdas reais;
PASS GPU/Arm valida a codificação ASTC esperada, sem transformar essas perdas em PASS.
No host, 256 blocos constantes são exatos, gradientes chegam a 4/255 e padrões
aleatórios a 222/255, média 54,74/255. O encoder é experimental e com perdas.

| BC7 4096², requisitos da imagem | Padrão | Opção ligada |
| --- | ---: | ---: |
| Um nível | 80 MiB | 20 MiB |
| 13 mipmaps | 106,75 MiB | 26,75 MiB |

Inclui o plano original e alinhamento; não mede RSS nem pico de conversão.
Os seis contadores GPU ficam zerados. GPU [56.0, 67.0] °C,
bateria [45.6, 46.5] °C, registradas sem pausa térmica/bateria.
Não houve teste de jogo, FPS, benchmark estável de upload ou CTS completo.

Binário final: `32fed8c3d69cb87cca29a3d3c23de3f37f0bb654e098351268de601f6918ccbb`, 18246616 bytes.
As tentativas antes dos reparos de alinhamento/sRGB estão fixadas separadamente
em `build.json`; seus resultados não são misturados com a matriz final.
