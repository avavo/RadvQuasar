# BC6H → ASTC HDR r3 — reaproveitamento de paletas

O protótipo calcula uma vez por candidato a paleta de valores interpolados
dos endpoints, reutilizando-a nos 16 texels e nas duas possíveis weight planes.
O modo base também reaproveita sua paleta. A busca de candidatos, o critério
de erro, a ordem de desempate e o bitstream permanecem iguais ao r2.

Três pares de processos alternados compararam o header do commit `68581f0b2`
ao atual, com o mesmo host, compilador e corpus. Cada processo mede a mediana
de cinco amostras de 10.240 encodes não constantes.

| Encoder | Mediana CPU |
| --- | ---: |
| r2 | 27,2907 ms |
| r3 | 19,7532 ms |

Redução de 27,6% no tempo desse teste, ou 1,38× a vazão. Não é tempo de GPU,
FPS de jogo nem garantia para outros padrões. Não se compara o número de
uma sessão antiga aos de outra máquina/carga.

Os 34.304 blocos do corpus ASTC, o modelo RGBA16F, os originais e as 3.585
entradas/saídas compute ficaram byte a byte iguais em todos os seis processos.
O decoder independente Arm continua confirmando os 34.304 blocos, incluindo
31.744 constantes FP16 exatas. O SPIR-V passa na validação.
Na GPU, os 3.585 registros coincidiram com o host, sem alteração das guardas
ou dos seis contadores de falha amostrados.

Persistem os limites do [r2](bc6h-astc-hdr-r2-20261020.md): padrões aleatórios
podem ter perda grande; valores negativos/não finitos são rejeitados;
BC6H signed continua com fallback RGBA16F no driver.
O descriptor nativo validado para ASTC LDR retornou cor de erro para payload
HDR, e o candidato de formato 147 retornou zero nos testes anteriores.
Esses testes não provam incapacidade física do hardware, mas impedem declarar
o caminho pronto. Não foram repetidos nesta otimização de saída idêntica.

O encoder continua separado do caminho de texturas do jogo. Não foi adicionada
`VK_EXT_texture_compression_astc_hdr`, uma variável BC6H ASTC, HDR10 de tela
ou um fallback silencioso com perda de faixa dinâmica.

[Evidência e reprodução](../../reports/bc6h-astc-hdr-r3-20261020/README.md).
