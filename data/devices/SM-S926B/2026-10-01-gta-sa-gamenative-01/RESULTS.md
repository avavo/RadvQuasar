# GTA SA x86 / GameNative / Quasar 0017 — imagem inicial e congelamento

2026-10-01, America/Sao_Paulo (UTC−03). **TESTED / FAIL neste cenário.**
O GTA SA iniciou e produziu imagem 3D, mas deixou de apresentar frames;
o usuário continuou ouvindo o jogo. **Controle informado pelo usuário:**
Samsung padrão não apresenta o problema, mudando apenas o driver no mesmo
contêiner/Proton/DXVK. Não capturamos a execução Samsung nesta rodada.

Isso aponta para uma diferença específica do caminho **Quasar ↔ Wrapper**,
não uma falha independente de configuração do GameNative. Não isola ainda
o culpado entre render, memória, sincronização e apresentação; o erro do
XServer pode ser consequência, não causa primária.

> Atualização posterior com DXVK info: dois lançamentos Quasar registraram
> `VK_ERROR_DEVICE_LOST`; o Samsung foi capturado e mantém frames após reset
> D3D9. **O Samsung também registra BadImplementation**, portanto esse erro
> sozinho não explica a falha. Descriptor buffers: Quasar=1/Samsung=0;
> desativação controlada ainda NOT TESTED, causa OPEN.
> [Novo A/B e plano vigente](../2026-10-01-gta-sa-dxvk-info-02/RESULTS.md).

## Configuração observada

- SM-S926B / Xclipse 940, Android 16, ADB shell, sem root nos diagnósticos.
- GameNative 1.2.1, `wrapper-gamenative`, Bionic.
- `proton-10.0-arm64ec-2`, FEX 2605, preset EXTREME.
- DXVK selecionado: `2.7.1-1-gplasync-0`, async=1, asyncCache=1.
- `WRAPPER_RESOURCE_TYPE=auto`.
- ID selecionado: `Quasar-v0.1.7-0017-r2`; DLL `d3d9` native e `winevulkan`
  carregadas. Apareceu o aviso de recusa de dma-buf específico do 0017.
- `WINEDEBUG=+warn,+err,+fixme,+loaddll`; **DXVK_LOG_LEVEL=none**.
  Não há log detalhado de DXVK/Wrapper para localizar a espera.

O [ZIP r2](../../../../packages/quasar940-adrenotools/README.md) contém o
SO validado `2bd05c94…cd687be`. ID e assinatura de log indicam o caminho
0017 em execução; o hash do SO privado instalado no app não foi lido.
A antiga falha de Wine 9.2 não encontrado foi superada nesta tentativa;
o Proton inicia o executável em WoW64.

## Linha do tempo do logcat

| Horário local | Observação |
| --- | --- |
| 14:46:07 | Proton, DXVK e ID r2 selecionados; lançamento de `gta_sa.exe` |
| 14:46:12.728 | Recusa de `system-uncached` pelo filtro de FD do 0017 |
| 14:46:22–14:47:44 | Contador frame-hook frequentemente ~60 fps; há imagem 3D, mas isso não prova gameplay estável |
| 14:47:49.361 | Métrica do app: GPU 100%, janela parcial de frames |
| 14:47:52.942 | XServer: `BadImplementation`, opcode −103 |
| 14:47:54.434 em diante | Novos samples: fps=0, GPU predominantemente 0%; processo do jogo continua vivo |

Trechos sanitizados, sem a lista completa de variáveis/configuração privada:

```text
14:46:07.261 Wine version is: proton-10.0-arm64ec-2
14:46:07.319 Adrenotools DriverID: Quasar-v0.1.7-0017-r2
14:46:12.728 radv: Xclipse: refusing foreign dma-buf (exporter 'system-uncached'); use opaque fd.
14:47:52.942 handleNormalRequest: XRequestError for opcode=-103: com.winlator.xserver.errors.BadImplementation
14:47:54.434 PowerMetrics: fps=0,0 p95=0,0ms slow=0/0 gpu=0%
```

O screenshot posterior mostra a cutscene do aeroporto com CJ; overlay de
FPS retido ~59,7/GPU 0%. **Não usar esse número como prova de FPS atual:**
os samples posteriores do frame-hook são zero e o usuário relata congelamento.
`gta_sa.exe` continuou com 74 threads; não houve término/crash registrado
deste lançamento. Um page fault/status 137 em 14:46:03 pertence à tentativa
anterior, não ao processo iniciado em 14:46:07.

## Revisão da apresentação X11

Na fonte pública GameNative, commit `375785a7f416ff5bcf2da90ca8cc3cf8b29e21f9`,
opcode −103 corresponde à extensão **Present**. Seu dispatcher aceita os
subopcodes 0, 1 e 3 e devolve BadImplementation para os demais.
O handler registra apenas o opcode principal nessa exceção.
[PresentExtension](https://github.com/utkarshdalal/GameNative/blob/375785a7f416ff5bcf2da90ca8cc3cf8b29e21f9/app/src/main/java/com/winlator/xserver/extensions/PresentExtension.java#L360),
[XClientRequestHandler](https://github.com/utkarshdalal/GameNative/blob/375785a7f416ff5bcf2da90ca8cc3cf8b29e21f9/app/src/main/java/com/winlator/xserver/XClientRequestHandler.java#L445).

**ANALYZED / hipótese:** request de apresentação não suportado ou mudança
de caminho provocada pela diferença de driver. Não conhecemos o subopcode
do request que falhou nem comprovamos que esse commit é a fonte exata do APK.
Coincidência temporal não permite declarar a causa encerrada. O controle
Samsung informado pelo usuário impede atribuir a falha apenas ao app.

Erros de winegstreamer/Quartz também apareceram durante vídeos. WineD3D/GL
foi inicializado, depois DLL native d3d9 e winevulkan foram carregadas;
isso não prova que o render principal tenha caído em WineD3D.
Sem `VK_ERROR_DEVICE_LOST` capturado, mas o log DXVK estava desligado;
não excluímos falha de GPU/fence por ausência dessa mensagem.

## Evidência local e privacidade

Capture UID do GameNative por logcat `main,system,crash`; janela de coleta
de 90 s, incluindo backlog desde 14:46, 3023 linhas. Outputs completos
ficaram ignorados em `quasar/build-gta-sa-capture-20261001-1447/`:

| Output local | SHA-256 |
| --- | --- |
| `gamenative.log` | `d5bf994fe065d464162a57beea40dbbdf58c3f192fd6b465bbb6f84388ce2b9f` |
| `screen.png` | `afd7cc43df672d622432731bbae3bdf9dddf39b04dac5163f4343dc903cbf683` |

Logs completos/screenshot não publicados no Git. Este relatório publica
somente configuração pertinente e trechos sanitizados. Nenhum app, prefixo,
driver ou parâmetro foi modificado; captura terminou, não há monitor ativo.

## Próximos controles úteis

1. Registrar Samsung no mesmo ponto do jogo e capturar seu log de apresentação.
2. Quasar 0017, mesma configuração, comparar **auto × opaque** para separar
   o fallback de memória do restante do caminho gráfico.
3. Habilitar logs DXVK/Wrapper para a reprodução: `DXVK_LOG_LEVEL=info`,
   `WRAPPER_LOG_FILE=/proc/self/fd/2`, `WRAPPER_LOG_LEVEL=info,error`.
4. Se necessário, instrumentar o subopcode/length/serial do request Present
   no app; só então decidir correção no Wrapper/XServer ou driver.

O resultado p71e/TestD3D no S721B continua válido para aquele workload, mas
**GTA SA com 0017 no S926B não está funcional neste teste**. P7.2 segue OPEN.
