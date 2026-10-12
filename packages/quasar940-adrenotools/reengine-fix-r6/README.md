# reengine fix r6 — candidato para teste

Compilado em 10/10/2026 para Xclipse 940 e instalado após a reconexão ADB.
O RE2 DX11 chegou à partida com DXVK 2.7.1 e `HANG_WA=2`; DX12 também
chegou à partida. A entrada foi corrigida no atalho, e o áudio DX12 foi
resolvido com FEX scalar TSO ligado e vector/memcpy TSO desligados,
conforme confirmação do usuário. **As sombras continuam defeituosas**,
inclusive no DX12 com DEPTH_SYNC=1. FPS/RAM ainda não têm comparação
pareada suficiente para aprovar o perfil.

SHA256 do ICD: `170171d90b260d3942a2e4c5d4d0374f4217ceb74ac68fea9bb4a7be02c81c8e`.
ZIP: `dist/RADV_Quasar_v0.2.5_reengine_fix_r6.zip`, também em Downloads.
O ZIP contém somente `meta.json` e `vulkan.quasar.so`, com nome
`reengine fix r6` no metadata.

## Correções ativas por padrão

- Diagnóstico de memória e seu caminho de saída não mudam a identificação
  dos shaders. Sincronização de profundidade também não invalida o cache.
  ASTC, layout e opções de compilação continuam identificados separadamente.
- A escrita Samsung de três registradores do binning é preservada, mas o
  terceiro registrador, de rasterização conservativa, agora atualiza o
  cache de estado e força a restauração do estado do aplicativo antes do draw.

O cache em disco continua em HOME/.cache, persistente, com o limite de
512MB observado no aparelho. **Não apagar o cache.** Uma nova compilação
do driver tem outra identificação por segurança: pode compilar de novo
na primeira abertura; depois reutiliza entradas compatíveis. Não forçar
a identificação da r5 para carregar binários antigos na r6.

## Caminhos opcionais preparados

Manter DXVK **2.7.1**, o preset escolhido pelo usuário e as sombras.
Os padrões globais de espera, ASTC, layout e profundidade são preservados.
A base do atalho DX11 já testada é:

```text
DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0 RADV_XCLIPSE_BC7_ASTC=1 RADV_XCLIPSE_CBFLUSH=meta FEX_TSOENABLED=1 FEX_VECTORTSOENABLED=0 FEX_MEMCPYSETTSOENABLED=0 DXVK_CONFIG=dxvk.numCompilerThreads=4
```

**Compilação DX11: 4 threads por padrão**. A coleta ADB posterior encontrou
`numCompilerTheads` no contêiner, uma grafia ignorada pelo DXVK. O atalho
DX11 foi corrigido para `numCompilerThreads`; os processos e logs novos
confirmaram quatro workers. O ganho de FPS/RAM ainda não foi quantificado
em uma comparação pareada. A variável está salva em
[re2-dx11.env](re2-dx11.env), e os scripts DX11 preservam esse padrão.
Ela configura o DXVK no atalho; o ZIP contém somente metadata e ICD.

O teste de descritores passou em seis controles pequenos no Wrapper real
e foi ativado no jogo, mas não demonstrou ganho de FPS. A opção foi
retirada do atalho para a próxima abertura manual. GPL permanece Auto.
Os contadores `pipelines` do HUD foram acrescentados para investigar as
quedas periódicas: nas duas janelas coletadas, os workers não consumiram
CPU e o cache não cresceu. A segunda durou 35,45 s; a captura seguinte
mostrou ~9–10 FPS, sem aviso de compilação. Havia limitação térmica e
aumento de swap; isso ainda não identifica a causa de cada queda.
[Evidência e próximos controles](COMPILATION.md).

Após a abertura manual sem os descritores, o log confirmou a opção
desligada e quatro workers; o usuário relatou nenhuma diferença nas
quedas. Os contadores permaneceram em 150 pipelines / 2.675 shaders
nas capturas, e não houve atividade nos compiladores durante 36,13 s.
No rastreio seguinte, a GPU operou entre 315–600 MHz e o aparelho atingiu
47,3 °C/status térmico 4. A pausa longa relatada não foi reproduzida na
janela completa de 14,98 s. Não há ganho medido para 40 FPS nem redução
de RAM aprovada; comparar uma nova mudança com o aparelho frio.

## BCn em um contêiner novo

A decodificação BC4–BC7 está no ICD r6. Não é necessário substituir
`libbcn_layer.so` nem modificar o APK. No novo contêiner, selecionar
Wrapper com o driver **reengine fix r6** e configurar:

```text
DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0
```

Essas variáveis retiram a emulação antiga do Winlator/Wrapper do caminho
para usar a correção do driver. Para reproduzir a conversão BC7→ASTC do
perfil RE2 atual, acrescentar `RADV_XCLIPSE_BC7_ASTC=1`; sem ela, a r6 usa
a decodificação interna para RGBA. BC1–BC3 seguem o caminho existente.
O ASTC continua opcional e conserva os defeitos de cabelo/roupas já
relatados. Importar o ZIP não configura automaticamente essas variáveis.
O caminho foi validado no contêiner atual; um contêiner recém-criado ainda
não foi testado nesta coleta.

Validar uma opção por vez, depois combinar somente as aprovadas:

| Opção | Objetivo | Controle disponível |
| --- | --- | --- |
| `RADV_XCLIPSE_HANG_WA=2` | Dreno nas barreiras, permitindo sobreposição entre draws | Sondas r6 BC4/5 passaram; partida abriu e usuário relatou FPS melhor, mas RAM pior; entrada posteriormente corrigida no atalho |
| `RADV_XCLIPSE_BC7_COMPACT=1` | Layout 4KiB nos planos BC7 original e ASTC, mantendo bytes, mipmaps e resolução | 13 casos GPU produziram bytes idênticos entre layouts, incluindo mips/array/cópia; ainda desligado na partida observada |
| `RADV_XCLIPSE_DEPTH_SYNC=1` | Flush completo DB/HTILE nas barreiras de profundidade | Dez readbacks de profundidade idênticos; usuário confirmou que as sombras ainda falham no DX12 com a opção ligada |

A economia calculada de **~89 MiB** é de requisitos de imagens, incluindo
o alinhamento do segundo plano. O alocador DXVK pode reaproveitar seus
blocos de memória; não equivale a 89 MiB garantidos de RAM física.
BC4/5, HDR BC6H, imagens 3D, imagens externas e sparse são preservados.
O encoder ASTC é o mesmo da r5, com os defeitos visuais já relatados.

## Validação no PC e próximo teste

- Compilação Android passou, sem avisos nos arquivos alterados.
- 23 controles do filtro real de identidade do cache passaram.
- 1.817 layouts originais reproduzidos exatamente pelo Addrlib real.
- Quatro restaurações do estado raster e duas ordens de flush completo
  passaram usando funções extraídas do fonte compilado; controle antigo
  de profundidade conservou a sequência.
- Replay 0047–0053: sete patches, dezoito arquivos, iguais ao fonte.
- Integridade do ZIP, arquitetura AArch64 e metadata conferidos.

Ao reconectar: selecionar a r6 em um atalho novo para evitar a configuração
antiga em cache do launcher; conferir o ambiente real do processo. A última
sessão chamada `r5-mode2-start` ainda executou modo 1, portanto não conta
como teste de partida do modo 2. Repetir cena/preset com temperatura
comparável, medir FPS/frametime e RAM; pausar/despausar a mesma cutscene.
Testar compaction com cópias/readback, múltiplos mipmaps, regiões e arrays.
Testar cache em duas aberturas normais, sem trocar o build/opções.
Usar caminho de trace novo por sessão quando medir memória; retirar a
coleta no perfil final. Não reduzir sombras nem remover proteção térmica.

## Testes após reconectar o ADB

- Instalação validou o SHA256 acima; os drivers anteriores e os atalhos
  DX12/contêiner 2 foram preservados. Um novo atalho `RE2 DX11 r6` foi
  criado para a base modo 1, sem trace, depth/compact desligados.
- Consultas maintenance4 core/KHR: **408/408 passaram** com compact
  desligado e outras **408/408 com ele ligado**. Nessa suíte de dimensões
  quadradas e até dois mipmaps o tamanho ficou igual; o alinhamento BC7
  passou de 64KiB para 4KiB nos casos maiores. Isso valida a opção ativa,
  não mede a economia de RAM da cena.
- BC4/BC5/BC6H e dez casos BC7/BC7 sRGB, incluindo padded, mip, array e
  imagecopy: **13 saídas byte-exatas entre os layouts**, guards íntegros e
  contadores SGPU iguais. BC7 ASTC continua falhando contra o BC7 original
  por perdas conhecidas; esses casos não são PASS de fidelidade.
- BC4/BC5, 256 draws: ~1,51/1,43ms no modo 1 e ~0,44/0,43ms no modo 2,
  sem diferenças nos pixels nem novos contadores de falha. Não traduzir
  esse microteste em ganho percentual do jogo.
- Duas execuções novas reutilizaram o decoder BC7 e o shader vertex do
  cache persistente (`radv_quasar_cache hit=1`). Ainda falta medir o cache
  quente de pipelines do RE2 em duas aberturas equivalentes.
- O usuário selecionou a r6 no atalho original. A sessão real `8250`
  carregou r6, ASTC=1, CBFLUSH=meta, **HANG_WA=2**, compact/depth padrão
  desligados, e ainda o trace antigo r5. A captura durante a partida
  marcou ~44 FPS, 8,49GB de RAM total do Android, 2.744MiB alocados pelo
  DXVK e ~2,91GB no contador GPU do processo. São capturas isoladas.
- As opções gráficas do INI antes/depois permaneceram iguais; apenas
  `MainMenu=True` passou para `False` ao entrar na partida. A coleta foi
  encerrada quando o usuário informou o reinício; nenhuma opção adicional
  foi ativada.

A entrada DX11 foi posteriormente corrigida no atalho (12/0, XInput
habilitado), mantendo o mesmo ICD; o usuário confirmou o funcionamento.
O defeito de sombra persistiu com profundidade padrão. Quatro controles
GPU de profundidade com a opção desligada/ligada produziram dez
readbacks idênticos, sem novos contadores SGPU; o teste posterior no DX12
não corrigiu as sombras da cutscene segundo o usuário.

Na retomada DX12, o usuário relatou Now Loading travado. A sessão já
estava encerrada por REMOVE TASK ao coletar. O atalho DX12 recebeu
entrada 12/0, trace desligado e DEPTH_SYNC=1, conservando HANG_WA=1,
COMPACT=0, BC7 ASTC e TSO scalar/vector/memcpy ligados. O ambiente da
nova sessão confirmou o perfil, e ela passou do carregamento para a
partida (~35 FPS, RAM total Android 9,30 GB em captura isolada). Isso
valida uma abertura, sem determinar a causa da parada anterior nem
comprovar correção de sombras, ganho de FPS ou economia de RAM.

O usuário confirmou posteriormente o defeito das sombras também com
DEPTH_SYNC=1. A troca temporária da saída PulseAudio de 44,1 para 48 kHz
não melhorou o áudio. Desligar apenas memcpy TSO também não resolveu.
Com vector TSO também desligado, mantendo scalar TSO ligado, o usuário
confirmou áudio corrigido. A thread AK::EventManage passou de cerca de
96–100% de um núcleo para 4–5% nas amostras posteriores. Esse perfil
corresponde ao FEX Intermediário com sobrescritas 1/0/0; Performance
também desliga scalar TSO e não corresponde ao teste aprovado.

Na volta ao DX11, a última sessão verificada usava r6, HANG_WA=2,
DEPTH_SYNC=0, COMPACT=0 e FEX 1/0/0. O usuário relatou cerca de 30 FPS
com quedas na compilação. Fechou o jogo para esfriar e optou por testar
depois. O teste de [4 threads de compilação](COMPILATION.md) foi preparado
no PC; depois o usuário informou que aplicou e funcionou, pedindo esse
valor como padrão. A confirmação é do usuário, sem nova coleta ADB ou
benchmark pareado. O driver e o ZIP não mudaram.
Repetir cache quente e medir a mesma cena com temperatura semelhante;
compact e a correção efetiva das sombras continuam pendentes.
