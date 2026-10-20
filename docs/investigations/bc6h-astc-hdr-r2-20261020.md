# BC6H → ASTC HDR r2 — 20/10/2026

O encoder ganhou candidatos de maior qualidade e passou novamente no host e
na GPU. O caminho de amostragem continua bloqueado: o descriptor candidato
147 devolve zero até com blocos LDR válidos, enquanto o controle 133 funciona.
**BC6H → ASTC HDR continua fora do driver usado pelos jogos.** Não há uma
variável nova nem mudança de fallback neste trabalho.

## Diagnóstico de amostragem

A nova [sonda](../../quasar/tools/vk-astc-hdr-descriptor-probe.c) usa
`VK_EXT_descriptor_buffer` para obter o descriptor completo de uma imagem
ASTC 4×4. Confere o formato original 133 e o dispositivo Xclipse 940 antes
de alterar exclusivamente os oito bits de formato do SRD GFX11. Aceita só
133 ou 147; não percorre valores desconhecidos nem altera a biblioteca.

| Formato do descriptor | Blocos enviados | Resultado | Componentes divergentes |
| --- | --- | --- | ---: |
| 133, controle nativo LDR | Void-extent LDR | Correto | 0 |
| 133 | Void-extent HDR | Cor de erro magenta | 704 |
| 147, candidato HDR histórico | Void-extent LDR | Zero | 640 |
| 147 | Void-extent HDR | Zero | 1.024 |

As quatro execuções mantiveram as guardas intactas e os seis contadores
de falha iguais antes/depois. A temperatura registrada foi 36–38 °C, sem
regra de interrupção por temperatura ou bateria. Não foram coletados logs
dos jogos, logcat ou dumps: os registros publicados contêm resultados
sintéticos estruturados.

Isso exclui o descriptor 147 neste caminho testado. Não demonstra que o
hardware físico jamais possa amostrar HDR, nem constitui conformidade
Vulkan para um formato não anunciado. O teste não fornece base para
anunciar `textureCompressionASTC_HDR`: a
[extensão Khronos](https://registry.khronos.org/VulkanSC/specs/1.0-extensions/man/html/VK_EXT_texture_compression_astc_hdr.html)
exige suporte ao perfil HDR nos formatos ASTC especificados. Os enums AMD
antigos para GFX9 não estabelecem o formato combinado do SRD GFX11 da 940.

## Encoder e qualidade

O [header compartilhado](../../quasar/include/quasar_astc_hdr.h) preserva o
candidato anterior de oito pesos e acrescenta:

- Um plano com dezesseis pesos e endpoints com 192 níveis.
- Dois planos de quatro pesos, permitindo selecionar R, G ou B como canal
  independente; endpoints com 160 níveis, empacotados em quints.
- Escolha do candidato por erro inteiro no espaço pseudo-log HDR. O
  candidato anterior continua disponível e é mantido quando os novos
  não melhoram esse critério.

O layout segue as regras de
[quantização e pesos ASTC](https://raw.githubusercontent.com/KhronosGroup/DataFormat/main/astc.txt).
Não foi copiado código do encoder Arm. O helper MIT de Lee Gao mantém sua
licença e autoria. O teste verifica, por busca exaustiva, que os 256 valores
de entrada usam o endpoint mais próximo entre os 160 disponíveis, sem
mudar o bit que seleciona o modo HDR direto.

O decoder independente Arm validou os 34.304 blocos produzidos; os 31.744
blocos constantes continuam exatos em FP16, incluindo zero e subnormais.
Todos os padrões negativos/não finitos continuam rejeitados, com saída
limpa. A validação inclui dimensões parciais e rejeição de dimensões
inválidas. Todos os cinco candidatos foram exercitados.

| Corpus, 512 blocos por linha | RMS anterior, stops | RMS r2, stops |
| --- | ---: | ---: |
| Gradientes | 0,08401 | 0,08352 |
| Intervalos estreitos | 0,03173 | 0,03134 |
| Ruído HDR | 7,44441 | 4,94512 |
| Quatorze modos BC6H com bits aleatórios | 1,47870 | 0,93446 |
| Bordas parciais | 0,06000 | 0,05876 |

Os corpora aleatórios são adversariais. A redução de erro em ruído foi
33,6%, e nos modos BC6H 36,8%, mas os erros restantes continuam altos.
Esses resultados não certificam qualidade geral para texturas de jogos.

A busca adicional aumenta o trabalho: no benchmark CPU de 10.240 blocos
dos cinco corpora variáveis, mediana de cinco medições, o protótipo anterior levou
5,5483 ms e o r2 62,5264 ms, cerca de 11,3 vezes mais. Essa medição é do
host; não é tempo de GPU nem custo por frame. O r2 é uma investigação
de qualidade e não substitui um encoder rápido em produção.

## Validação GPU e identidade

O shader SPIR-V validado tem SHA-256
`7641770e6cc6ed64aa21ef4ddc5788f1d875f27d82141f1122ba992ea3d55b35`.
Executado em compute, produziu os 3.585 registros esperados byte a byte,
sem corrupção das guardas. Os 1.961 blocos aceitos foram novamente
decodificados pela Arm, com valores finitos, alfa 1 e pico 65.504. Os
1.624 blocos signed que contêm valores negativos permanecem rejeitados.

A biblioteca usada para os testes é a anterior otimizada, SHA-256
`be9474f98cf080e0bfdc4b9dc2e134dfbf9e9df5d18168c304b9960869a1de7a`;
o shader novo foi carregado separadamente pela sonda. A temperatura GPU
foi 36→48 °C, sem alteração dos contadores de falha. Não houve execução
de jogos nem coleta dos seus logs.

O [verificador offline](../../quasar/scripts/verify-bc6-astc-hdr-r2.py)
confere hashes das fontes, SPIR-V e fixtures, a saída real da GPU e a
decodificação independente. As evidências estruturadas ficam em
[reports/bc6h-astc-hdr-r2-20261020](../../reports/bc6h-astc-hdr-r2-20261020/README.md).
O [manifesto](../../quasar/radv-integration/bc6h-astc-hdr-prototype-r2-20261020/manifest.json)
identifica este protótipo separadamente dos perfis de build de produção.

BC6H unsigned continua com RGBA16F por padrão ou RGB9E5 quando solicitado;
BC6H signed continua RGBA16F. Converter ASTC de volta para RGBA16F antes
de amostrar precisaria novamente dessa representação e não entregaria a
economia de memória pretendida.
