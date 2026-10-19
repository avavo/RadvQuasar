# Consolidação do estado e runtime — r6, 19/10/2026

Esta rodada continua a [r5](port-policy-identity-r5-20261019.md). O comparador
textual inalterado passa de **28 ocorrências em 21 arquivos para 9 em 7**.
A redução não mede autoria ou origem independente de algoritmos.

## Implementação

A geração dos descritores passa a existir apenas em `ac_compiler_info`.
O campo duplicado de `radeon_info` e sua cópia saem; seleção de imagem,
buffers, registradores e shaders leem o mesmo valor no bloco do compilador.
A seleção ocorre antes do preenchimento dos demais campos, sem zerar nem
sobrescrever a geração. A chave permanece com 64 bytes e enum no offset 4.

O marcador de frame muda do encaminhador RADV para a função comum
`QueueSignalReleaseImageANDROID`, antes da inicialização do semáforo. A função
RADV redundante sai; o restante do corpo comum permanece igual, incluindo
esperas, envio vazio quando não há semáforos e exportação do fence. O caminho
WSI por submit permanece separado. O getter Android recupera o nome upstream;
o cache é aplicado no chamador, retirando outro encaminhador.

O ID de família do kernel continua `0x93`, agora no contrato de dispositivo
Quasar. A troca do nome da feature de gralloc é apenas organização do build;
parser e chamada permanecem iguais. Seis includes redundantes e duas anotações
saem. Nenhum aviso de copyright ou licença é removido.

## Contagem das 28 ocorrências

| Decisão | Linhas coincidentes |
| --- | ---: |
| Estado duplicado / encaminhadores consolidados | 8 |
| Dependências redundantes | 6 |
| Namespace do build de gralloc | 2 |
| Constante de plataforma migrada, mesmo valor | 1 |
| Comentários removidos, comportamento preservado | 2 |
| Contratos e texto genérico preservados | 9 |

Das nove restantes, três são exportações obrigatórias do carregador Vulkan,
duas são o campo e o identificador SPIR-V de passthrough, duas representam
bytes da chave do compilador, uma identifica o cache interno do decoder BC e
uma é a condição de geração GFX10. Trocar esses nomes apenas para zerar a busca
não substituiria implementação. Os nove resultados brutos continuam publicados.

## Validação e reprodução

O teste novo executa os corpos reais anterior/atual do preenchimento do
compilador com seus tipos reais: **665.600 pares**, comparação de todos os
64 bytes e segunda inicialização. O kernel é uma dependência simulada com
constantes extraídas do header DRM. Três verificações estruturais adicionais
conferem a posição do marcador Android, o getter de propriedades e o gralloc;
essas verificações não executam fences.

Passam também identidade/IP, plataforma, roteamento, oito configurações de
integração, contrato, clear/PM4 e opções com 8.000 consultas concorrentes.

O [perfil r6](../../quasar/radv-integration/vendored-mesa-port-policy-r6-20261019/source.json)
fixa 13.031 entradas: 23 existentes alteradas e um novo teste em relação à r5.
As duas alterações nos testes anteriores adaptam seus fixtures históricos ao
ID de família atual, mantendo os valores de referência. Os perfis anteriores
permanecem históricos e exigem suas entradas correspondentes.

```powershell
python quasar/scripts/mesa-source.py --profile quasar/radv-integration/vendored-mesa-port-policy-r6-20261019/source.json
python quasar/scripts/test-port-runtime.py --baseline <snapshot-r5> --mesa-build <build-gerada> --zig <zig.exe> --output <saida-nova>
```

[Relatório e evidência](../../reports/audits/quasar-port-policy-r6-20261019/README.md).
O candidato é separado do ZIP MM Memory r2 entregue. Não há mudança de driver
selecionado no Winlator, de configuração de jogo ou de controle térmico Android.
Os runners registram temperaturas sem corte por temperatura ou bateria.

As perdas existentes nos encoders BCn e os limites de alias parcial permanecem.
Não se afirma melhoria de FPS, correção visual em jogos, redução de RAM medida,
CTS completo ou apresentação concorrente com compositor.

## Resultado nativo desta build

A build nova concluiu 874 etapas. A biblioteca stripped tem **18,150,112 bytes**,
SHA-256 `a89572cedb3c764befbdf47f4915aaeb309c6cc6006760f0093bc4ae83b29bc1`. Perfil e quatro exportações conferidos
após compilar. Passam os 21 controles; UUID, 317 linhas de capacidades e 153
valores de features permanecem iguais aos da r5.

Os 28 pares BCn têm pixels/status idênticos byte a byte em 56 processos, com
os mesmos 32 PASS e 24 FAIL contra a referência CPU. A matriz cobre modos
0/1/2, tight/cópia entre imagens, BC4/BC5/BC6H unsigned/BC7, com quatro pares
adicionais signed/sRGB. BC5 ASTC fica ligado; RGB9E5 e alias BC7 ficam desligados.

A sonda Android passa nas duas bibliotecas: **32 frames**, metade sem semáforo
de espera e metade com um, fences nativos e zero pixels errados. Não abre
superfície nem compositor e mantém ADPF desativado; isso limita a conclusão.
Os seis contadores GPU permanecem em zero. GPU 37–44 °C e bateria
34.7–36.8 °C, registrados sem pausa automática.
