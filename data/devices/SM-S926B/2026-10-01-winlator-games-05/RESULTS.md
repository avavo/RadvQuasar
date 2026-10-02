# Winlator Ludashi: Cuphead DX11/x64 e GTA SA DX9/x86 — corrupção e device loss

Nota posterior: Cuphead diag1 TESTED / FAIL, primeiro timeout instrumentado
capturado; fix nativo 0019 e ZIP diag2 entregues, gameplay/visual ainda
pendentes. [Rodada seguinte](../2026-10-01-cuphead-pool-06/RESULTS.md).
As classificações abaixo são o snapshot anterior.

2026-10-01, SM-S926B / Xclipse 940, Android 16, ADB sem root.
Relato do usuário + três screenshots + captura imediata antes de desconectar
ADB. **O pacote diag1 ainda NÃO foi testado nestes jogos.** Nenhum novo fix
de ICD/ZIP, alteração de contêiner, jogo/config, root, reboot ou GPU probe.
Produção segue Mesa `26.3.0-devel` `e1f3f372` + **0001–0018**.

## 1. Conclusão e classificação

O Ludashi inicia os dois jogos com Quasar e há conteúdo renderizado, mas
**ambos registram `VK_ERROR_DEVICE_LOST` em command submission**, além da
corrupção visual relatada/mostrada. Não é PASS estável/perfeito nem base para
quantificar "quase 100%" de compatibilidade. Há avanço real de integração:
DX11/x64 e DX9/x86 chegam ao gameplay, segundo o usuário.

Os controles Samsung não apresentam o mesmo defeito segundo o usuário;
nos logs dos controles não há device loss nas janelas capturadas. Isso não
prova estabilidade indefinida nem igualdade de inputs/duração/frame time.
**Inferência:** o problema não se limita a 32 bits ou ao GameNative. Ainda
não foi provado que a corrupção e a perda do device tenham uma única causa.

## 2. Identidade e configurações realmente capturadas

APK `com.ludashi.benchmark`, UID 10456, `versionName=7.1.4x-cmod`,
`versionCode=20`, DEBUGGABLE. O rótulo "Winlator Ludashi" vem do usuário;
não identificamos seu commit/fork exato a partir desse versionName.
O [upstream Ludashi](https://github.com/StevenMXZ/Winlator-Ludashi) descreve
o uso de outro package name; é referência, não prova de identidade deste APK.

ICD instalado no diretório `contents/adrenotools/Quasar-v0.1.8-0018/`:
SHA-256 **`b2012f5c0050444aa79515bd15983af4420578c43644cc9022626a08a4450bec`**,
igual ao SO de produção 0018. Loader registra esse caminho nos dois
lançamentos Quasar; DXVK identifica `Wrapper(Quasar MAGELLAN Mesa 26.3.0-devel)`.
Portanto não são execuções do addon diag1 nem apenas um ZIP antigo de nome parecido.

Cabeçalhos PE lidos sem executar/modificar os arquivos:

- Cuphead.exe: assinatura PE em `0x110`, machine **`0x8664` / AMD64**.
- gta_sa.exe: assinatura PE em `0x80`, machine **`0x014c` / I386**.

Nas quatro execuções selecionadas: **Proton `11.0-2-arm64ec-1`**,
`WRAPPER_RESOURCE_TYPE=auto`, `WRAPPER_EMULATE_BCN=3`, `DXVK_LOG_LEVEL=info`.
Cuphead: DXVK **`v2.3-1-gplasync`**, D3D11 usando feature level **11_1**.
GTA SA: DXVK **`v2.3.1-1-gplasync`**, caminho D3D9.
O GameNative anterior usou Proton 10 ARM64EC-2 / DXVK 2.7.1 GPLAsync e o
último controle opaque/off. Apesar da intenção de usar "mesmas configs",
**os runtimes/modos capturados não são idênticos entre os dois apps**.
Dentro do A/B Ludashi, estes valores coincidem entre Quasar e stock.

O anúncio máximo de feature level difere no Cuphead (Quasar 12_1, stock
11_1), mas **ambos efetivamente escolhem 11_1**. Não atribuir a falha a
"Cuphead usa DX12" por causa do máximo anunciado.

Uma UI/hook do PID 24900 ainda mostra/carrega a seleção Quasar anterior,
mas **o adapter que o DXVK do GTA cria é Samsung**. Identificar o backend
pelo adapter do jogo, não somente por spinner/HUD ou hook de outro contexto.

## 3. Quatro execuções isoladas por PID

Linhas referem-se ao snapshot privado `ludashi.log` de SHA indicado abaixo.
Resumo reproduzível: [launch-summary.json](launch-summary.json).

| Jogo / backend | PID host | Game header | Primeira perda do device | Resultado capturado |
| --- | --- | --- | --- | --- |
| Cuphead / Quasar 0018 | 19044 | 21:05:16.903, linha 2250 | 21:06:30.909, linha 3558 | DEVICE_LOST, 74,006 s do Game header |
| GTA SA / Quasar 0018 | 22583 | 21:07:03.792, linha 7239 | 21:07:59.743, linha 10901 | DEVICE_LOST, 55,951 s do Game header |
| GTA SA / Samsung | 24900 | 21:08:36.749, linha 15458 | nenhuma na janela | NO_DEVICE_LOSS_OBSERVED, janela de logs 84,608 s |
| Cuphead / Samsung | 26323 | 21:10:07.522, linha 26550 | nenhuma na janela | NO_DEVICE_LOSS_OBSERVED, janela de logs 110,057 s |

Esses intervalos incluem loading/menus; **não são duração medida de gameplay**.
O GTA Quasar tem último Device reset às 21:07:04.292: **55,451 s até loss**.
Isso não sustenta um timeout fixo de 10–12 s contado de qualquer reset D3D9.
D3D9 reset não é evidência de reset físico do kernel.
As 4/11 mensagens repetidas de device loss são a cascata após o primeiro
erro, não quatro/onze faults independentes provados.

Nos stocks aparece `VK_ERROR_SURFACE_LOST_KHR` no fim (GTA 21:09:59.839;
Cuphead 21:11:56.029), perto do encerramento das sessões. É erro diferente
de device loss; os registros não bastam para atribuí-lo a um crash de GPU.
O histórico Android desses quatro PIDs termina em **EXIT_SELF/status=0**.
Logo "crash" do relato descreve a falha percebida do jogo; não demonstramos
SIGSEGV do processo host nas duas execuções Quasar selecionadas.

Existem crashes **anteriores** no buffer: Java IllegalStateException no
FragmentManager às 20:43 (PID 19150) e SIGSEGV em caminho AAudio/memcpy às
20:44 (PID 20514). Não são os PIDs/janelas da tabela. Não misturar essas
stacks com a causa da corrupção/device loss das sessões de 21:05–21:11.

## 4. Evidência visual preservada

As três imagens foram copiadas sem edição. Não há screenshot de stock
anexado nesta mensagem; ausência de artefatos no stock é relato do usuário,
com ausência de device loss corroborada nas janelas dos logs.

- [Captura 1](screenshots/corruption-1.png): região 2D reconhecível e texto,
  faixas/grade multicolorida e área preta; controles Android legíveis.
- [Captura 2](screenshots/corruption-2.png): conteúdo fragmentado em regiões
  retangulares e grade multicolorida, grande área preta; controles legíveis.
  Associação com Cuphead vem do contexto do relato, não de metadados do PNG.
- [Captura 3 / GTA SA](screenshots/gta-corruption.png): cena e personagem
  reconhecíveis, ruído periódico multicolorido sobre superfícies e quadro
  do jogo; overlay de controles Android permanece legível.

O HUD mostra 101/402/1, mas isso **não valida FPS correto ou gameplay estável**;
GPU N/A não significa GPU ociosa/morta. Os screenshots isolados não revelam
o formato Vulkan, pitch, swizzle, lifetime, shader ou endereço que falhou.

## 5. Hipóteses úteis — não correções declaradas

**Mais prioritário investigar o caminho comum RADV/Wrapper de imagens e
recursos:** endereços/binding/offset/lifetime; layout de imagem/tiling/pitch/
swizzle e descriptors; cópia/upload/amostragem ou render target/apresentação
intermediada. A periodicidade visual é compatível com leitura/escrita/layout
errado, mas também pode vir de shader/state errado; não identifica o mecanismo.
Um erro de sincronização/lifetime pode ser comum à corrupção e ao loss;
isso continua hipótese até a primeira falha de baixo nível.

BCn/upload é outra fronteira a examinar porque BCn=3 está no ambiente e o
port tem limitações de BC4–BC7. **Não sabemos os formatos culpados nem o
Wrapper exato do Ludashi**; o [informe anterior do Wrapper GameNative](../../../../quasar/docs/level2-20260929/informe-opus-wrapper-auto.md)
não prova que o mesmo caminho/enum foi usado aqui. Não trocar BCn às cegas.

Leitura estática da fonte 0018: FMASK já está desligado no 940 pelo 0013;
DCC de MSAA também é recusado quando `!use_fmask`. DCC não é globalmente
desligado: `radv_use_dcc_for_image_early` decide por imagem, e recusa external
handle sem DRM modifier. Portanto é errado diagnosticar "FMASK antigo" ou
"DCC em toda imagem importada" somente pela aparência. Faltam create-info,
formatos, layouts e comando responsável desta carga. Não alteramos esses gates.

Os casos compute-image padrão FAIL/wave64 PASS da [P7.2](../../../../quasar/docs/dxvk-compatibility.md)
são pista de um limite adicional, não prova de causa de fragment shaders ou
permissão para force-wave64 global. TF falha no probe, mas não foi observado
seu uso nestes jogos, e não explica automaticamente ambos os caminhos DX9/DX11.
0016/RMILAYOUT, CVC-init e import32 do 0018 já constam no binário identificado;
não reverter um fix PROVEN pela semelhança visual com fases antigas.

## 6. Coleta completa antes de retirar ADB / privacidade

Snapshot do UID Ludashi: **3.708.459 bytes**, SHA
`fd2c161ffd75c2027a06a4264f7b78f170a37d6c0bbfb8d31dc255f49f51f6e9`.
Logcat de **todos os buffers**: **124.278.150 bytes**; hashes/arquivos em
[capture-manifest.json](capture-manifest.json). Também salvos Wine debug
GameNative, exit-info dos dois apps, identidade instalada e cabeçalhos PE.
Busca por logs internos do Ludashi retornou vazio; nos diretórios dos jogos
só se encontrou `gta_sa_d3d8.log` vazio. Isso não prova ausência de logs fora
dos diretórios/nomes procurados. O stderr DXVK está no logcat e foi preservado.

Outputs locais privados/ignorados: `quasar/build-winlator-ludashi-20261001-01/`
e `quasar/build-winlator-alllogs-20261001-01/`. Logcat completo contém dados
de outros apps; não publicar nem stagear. Publicamos só screenshots fornecidos,
hashes, whitelist de configuração e resumo dos quatro processos selecionados.
Não se limpou logcat, não se reiniciou app nem se modificaram arquivos do jogo.

## 7. Próximo teste do usuário / não iniciar agora

O ZIP **Quasar-v0.1.8-diag1** continua idêntico, disponível em Downloads do
PC/aparelho. Trocar **apenas o ICD**, preservando as configurações efetivas
do Ludashi deste A/B (`auto`, BCn=3 e DXVK/Proton por jogo). Não impor
opaque/off do GameNative a esta reprodução. Logger ligado por padrão.
Priorizar um jogo por sessão; confirmar READY do processo e coletar assim
que corromper/perder vídeo, antes de fechar. Separar o quadro corrompido do
instante de device loss. No PC, com ADB novamente disponível:

```powershell
./quasar/scripts/collect-gta-diag.ps1 -Package com.ludashi.benchmark
```

O coletor foi generalizado para UID do pacote informado, sem alterar seu
default GameNative. Winlator não tem o Wine log público do GameNative;
logcat captura stderr e os marcadores Android. Flag nova conferida no host;
não se anuncia execução ADB dessa nova flag após o aparelho ser liberado.
Parser das sessões: `summarize-winlator-log.py`, testes host 6/6 PASS.
Também PASS: seis testes do resumo diag1, quatro do verificador de logger
e seis do verificador 0018 — **22 testes host afetados**, não a suite inteira.
PowerShell do coletor passou no parser de sintaxe; pacote inválido é
recusado antes de chamar ADB. Não foi criado output nem feito teste GPU.
Logger CPU diag1 já PASS no S926B; **execução ICD/GTA/Cuphead diag1 NOT TESTED**.

Não ativar `RADV_DEBUG=hang` indiscriminadamente: a [documentação Mesa](https://docs.mesa3d.org/drivers/amd/hang-debugging.html)
explica que esse modo adiciona sincronização e pode ocultar falhas de sync.
UMR/controle de recovery do kernel não são soluções disponíveis/provadas
no Android sem root deste teste. Usar primeiro o addon de primeira falha,
que não muda timeouts nem adiciona submits/sync de GPU.

Docs atuais atualizados; mirror ChatGPT/quasar permanece junction do workspace.
