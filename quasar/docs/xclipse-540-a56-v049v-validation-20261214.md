# Quasar v0.4.9V — Galaxy A56 e correção BCN

Data: 2026-12-14
Dispositivo: Samsung Galaxy A56 `SM-A566E`, Exynos 1580 (`s5e8855`)
GPU: Xclipse 540 ARIEL

## Pacote V com correção do evento

- Mesa `27.0.0-devel`, Android 34, build `release` com ThinLTO; commit-base
  `327149eb7eb47c6dcf67e9a618ee5597312f4f11`.
- Perfil congelado: `dist/a56-xclipse540-validation/source.v-eventfix.json`,
  SHA-256 `82c4e5138db185a131b2527d5770c7b965a3711a8cf00c9ca6c0f77414da0ff8`.
- Biblioteca sem strip: SHA-256
  `33d0c64ee2352630d0090417154e63d8825a8fcc51193f22d0a32d3db6e69345`.
- Biblioteca empacotada: SHA-256
  `bb87bed15767a85298b93e14dfc2c802950a834c2cfece48b53178907b9800aa`
  (16.377.096 bytes).
- [RADV_QUASAR_v0.4.9V.zip](../../dist/RADV_QUASAR_v0.4.9V.zip): CRC passou,
  SHA-256 `a98351094b800984e34ebbab4347b8dc5873038ef28681d9424c3a2683d74181`
  (5.848.365 bytes). Copiado para `/sdcard/Download/RADV_QUASAR_v0.4.9V.zip`;
  o SHA-256 confirmado no A56 é idêntico ao do ZIP local.
- A emulação de imagens BC agora fica ligada por padrão somente na Xclipse 540;
  `RADV_XCLIPSE_BC_EMULATION=0` desliga a opção. O estado entrou no ABI do cache
  de pipeline. Nenhuma propriedade Android persistente foi alterada.

## Build V anterior à correção do evento

O pacote anterior tinha SHA-256
`5d06b7f90c2c6b9bc17d132a7ca64068c55e121d10c21dd88aea8c5d0b1ad4f7` e
biblioteca `1fca3173dd61d0c1712741121802c5fb021adf9cac16d0ea7627e9a45072f9dd`.
Ele foi copiado para Downloads e verificado no A56 antes desta atualização.

## Validação do binário empacotado no A56

O teste rodou como root via ADB, carregando a biblioteca empacotada diretamente.
`RADV_XCLIPSE_BC_EMULATION` e `debug.radv_xclipse_bc_emulation` estavam ausentes;
o log de inicialização confirmou BC image emulation `on`.

- **BCn: 16/16 passaram** no perfil padrão, sem variável de ativação: BC1,
  BC1 RGB e sRGB, BC2, BC3, BC4 UNORM/SNORM, BC5 UNORM/SNORM, BC6H unsigned /
  signed e BC7 UNORM/sRGB. As consultas de formato passaram e não houve pixels
  fora da tolerância nem violações de guarda.
- **Triângulo vermelho: 2/2 passaram**. Cada readback encontrou 1.152 pixels
  vermelhos e 2.944 pretos, com zero pixels incorretos e zero violações de
  guarda.
- A temperatura foi registrada, sem corte automático: durante BCN, G3D ficou
  em 50 °C e a bateria em 31,1 °C; durante o triângulo, G3D ficou em 45 °C e a
  bateria em 31,6 °C. O caminho de contadores `/sys/kernel/gpu/gpu_info` não
  estava disponível nesta execução.

## Pokémon Legends: Z-A — análise dos logs

O primeiro par de logs foi feito antes da correção BCN. O log `20261214-123027`
confirma uma nova tentativa com Quasar `v0.4.9V` no Galaxy A56: o jogo chegou ao
vídeo, renderizou até o frame 64 e parou na submissão 65, sem alcançar a fence
65 após 6,1 segundos.

Nos logs anteriores à correção, o driver reportou formatos de textura BCN sem suporte: Vulkan
`139` (BC4 UNORM), `145` (BC7 UNORM), `144` (BC6H SFLOAT) e `141` (BC5 UNORM).
O jogo então tentou ler algumas dessas texturas sem view válida. O V anterior
só anunciava essa emulação quando a variável por processo estava ligada; ela
não estava definida no log do jogo. O build atual liga o caminho já validado
para a Xclipse 540 por padrão, o que deve eliminar esse grupo de texturas sem
view.

Nos logs após a correção, os erros de formato BCN e as views de textura sem
suporte desapareceram. Isso confirma que a emulação BCN corrigiu essa parte,
mas não o travamento. A tentativa `20261214-123027` parou na fence/submissão
65; a `20261214-124800` parou na fence/submissão 72. Ambas relatam 116 draws e
70 clears/cópias. O aviso de cópia de `VkFormat 130`
(`D32_SFLOAT_S8_UINT`) permanece e indica que o app precisa usar desenho em
vez de blit para essa cópia.

As execuções `115836`, `123027` e `124800` mostram quatro captures de transform
feedback do mesmo shader imediatamente antes da falha. É uma pista repetível,
mas não prova que streamout causou o hang. A tentativa `124800` registra estado
térmico Android `0` e headroom `0,66`; a frequência da GPU não foi lida pelo
overlay.

A reprodução `130016` foi feita com a propriedade correta, `debug.mesa.radv.debug=hang`,
e o RADV salvou o dump. O processo terminou em `SIGABRT` depois de salvar o
relatório porque esse modo de diagnóstico aborta ao detectar o hang; esse abort
não identifica a causa original do jogo. No `trace.log`, o CP chega ao trace
point 1 e para em `WAIT_REG_MEM` (comparação igual a `1`, máscara `0xffffffff`)
no VA `0xffff800100004000`. O `addr_binding_report.log` identifica esse endereço
como um `VK_OBJECT_TYPE_EVENT`. O trace point 2, depois do `CmdPipelineBarrier`,
nunca é alcançado. `vm_fault.log` está vazio; o dump não registra o conteúdo do
evento nem quem deveria sinalizá-lo, então o sinal ausente ainda não está
explicado.

## Correção orientada pelo dump e pela fonte do Jim

Conferi a fonte atual do Jim: o caminho `CmdWaitEvents2` também espera com
`WAIT_REG_MEM`; trocar ou ignorar essa espera não seria uma correção segura.
Na criação de eventos em GTT, porém, o Jim pede `RADEON_FLAG_PREFER_LOCAL_BO`.
O Quasar já traduz essa flag em `AMDGPU_GEM_CREATE_VM_ALWAYS_VALID` e mantém
esses BOs fora da lista de residência de cada submit. Apliquei essa política
somente aos eventos GTT do Quasar. O dump associa precisamente o endereço
preso ao BO de um evento. O campo `has_vm_always_valid = 1` do relatório da GPU
indica suporte do winsys/kernel; ele não confirma por si só que o BO desse
evento específico recebeu a flag. Fontes comparadas:
[criação de eventos no Jim](https://github.com/JimVulkan/radv-xclipse/blob/main/src/amd/vulkan/radv_event.c#L49-L55)
e [espera do evento](https://github.com/JimVulkan/radv-xclipse/blob/main/src/amd/vulkan/radv_cmd_buffer.c#L16416-L16435).

O build de teste, com essa alteração, passou na própria Xclipse 540:

- Probe do evento: **8/8 ciclos** de estado inicial, set/reset no host e
  set/wait/reset na GPU, com todas as fences concluídas.
- BCn padrão, sem variável de ativação: **16/16 padrões PASS**.
- Triângulo vermelho: **1/1 PASS**, 1.152 pixels vermelhos, 2.944 pretos,
  zero pixels incorretos e zero violações de guarda.
- Temperaturas registradas antes e depois. O serviço térmico ficou em status
  `0`; a TMU G3D não estava legível nesta captura e o runner não interrompeu
  nenhum teste por temperatura.

O probe confirma o fluxo básico de eventos no build candidato, além das
regressões indicadas; **Pokémon ainda não foi reexecutado com este build**,
então o hang do jogo não pode ser marcado como resolvido. As propriedades
temporárias de diagnóstico foram apagadas.

## Evidências e limites

- [Matriz BCN sem override](../../dist/a56-xclipse540-validation/v049v/bcn-default-no-env-root-summary.json)
- [Logs completos da matriz BCN](../../dist/a56-xclipse540-validation/v049v/bcn-default-no-env-root.log)
- [Triângulo com o binário atualizado](../../dist/a56-xclipse540-validation/v049v/triangle-bcn-default.log)
- [Resumo e temperaturas do triângulo](../../dist/a56-xclipse540-validation/v049v/triangle-bcn-default-summary.json)
- [Probe de eventos no build com a correção](../../dist/a56-xclipse540-validation/v049v/eventfix-20261214-vk-event-probe.log)
- [BCn 16/16 no mesmo build](../../dist/a56-xclipse540-validation/v049v/eventfix-20261214-bcn16-repeat.log)
- [Triângulo vermelho no mesmo build](../../dist/a56-xclipse540-validation/v049v/eventfix-20261214-triangle.log)
- [Temperaturas antes](../../dist/a56-xclipse540-validation/v049v/eventfix-20261214-temperature-before.txt) e [depois](../../dist/a56-xclipse540-validation/v049v/eventfix-20261214-temperature-after.txt) dos testes
- [Dump RADV 130016](../../dist/a56-xclipse540-validation/v049v/hang-20261214/radv_dumps_11479_2026.12.14_13.00.18/trace.log)
- [Log do jogo 130016](../../dist/a56-xclipse540-validation/v049v/hang-20261214/0100F43008C44000-20261214-130016.log)
- [Perfil da fonte com a alteração](../../dist/a56-xclipse540-validation/source.v-eventfix.json)
- [Manifesto do build](../../dist/.quasar-v-bcn-fix-build/quasar-radv-build-manifest.json)
- [Validação do pacote e entrega](../../dist/.quasar-v-bcn-fix-build/package-validation.json)
- [Log completo do teste 124800](../../.codex-attachments/92846a26-3613-4675-b174-0cd4feb0ca20/efdcce03-cbe0-4712-8854-7eef2ce1b98c/0100F43008C44000-20261214-124800.log)
- [Digest do teste 124800](../../.codex-attachments/92846a26-3613-4675-b174-0cd4feb0ca20/b8a07d41-21f6-4a78-a03d-01ec335ea1ec/0100F43008C44000-20261214-124800.digest.txt)

Estes resultados cobrem probes Vulkan e padrões de textura no A56, não uma
partida completa nem CTS Vulkan. Pokémon Legends: Z-A precisa ser testado de
novo com este ZIP. A Xclipse 940 MAGELLAN não foi validada por este build.

## Limites confirmados na revisão posterior

O dump também não preserva `VkEventCreateInfo.flags`, e `bo_history.log` não
registra as flags da alocação. Se o evento foi criado com
`VK_EVENT_CREATE_DEVICE_ONLY_BIT`, o driver usa VRAM e a alteração restrita a
eventos GTT não se aplica.

O probe do pacote usa um evento comum, host-visível, e exercita a API legada
`vkCmdSetEvent` / `vkCmdWaitEvents` / `vkCmdResetEvent`; a rotina comum do Vulkan
encaminha o wait para `CmdWaitEvents2`. Set, wait e reset ficam no mesmo command
buffer e na mesma fila. Isso valida esse fluxo sintético no binário, mas não
reproduz uma dependência entre submissões como pode haver no Pokémon e não
demonstra que a flag de residência resolveu o hang do jogo.

Depois de empacotar, `mesa/src/amd/vulkan/radv_event.c` recebeu uma guarda
`quasar_soc_is_supported_xclipse()` e o include do contrato Quasar. O hash do
arquivo atual é `22e531c8f80a9afa9ff922adb3e9662c71493269a798a324e4cec3b7474eb9dc`;
o perfil congelado para a biblioteca entregue registra
`77e2d6c526ba417cf73f1e683cf10ee842e763e269db385c2176dd2429cf5cbb`. A guarda
inclui a Xclipse 540, então seleciona a mesma flag no A56; ainda assim, o fonte
atual não é byte a byte o fonte da build entregue. O ZIP foi mantido intacto e
continua correspondendo ao hash já verificado no aparelho.

## Log 13:55 e candidata de sincronização VGT

O reteste do pacote V entregue, log
[`0100F43008C44000-20261214-135508.log`](../../dist/a56-xclipse540-validation/v049v/hang-20261214-135508/0100F43008C44000-20261214-135508.log),
confirma que ele ainda falha: a submissão 66, frame 65, deixa a fence 66 presa
por 6,1 s. A submissão contém 116 draws e 70 clears/copies, sem draws
ignorados. O trace registra quatro capturas de transform feedback do mesmo
shader antes da parada (432, 56, 976 e 78 vértices). Isso torna streamout uma
hipótese concreta, mas ainda não prova a causa. O aviso separado de cópia de
`VkFormat 130` continua no log.

Preparei uma candidata de teste derivada da biblioteca U, a base mais nova da
linha que será empacotada como V. A revisão da U registra que a política
`RADEON_FLAG_PREFER_LOCAL_BO` para eventos já está incluída nessa linha. A
alteração de código acrescenta somente a Xclipse 540 à seleção do RADV para o
workaround VGT existente; `radv_after_draw()` então solicita
`AC_BARRIER_VGT_STREAMOUT_SYNC` após draws quando streamout está ativo.
Isso é uma tentativa dirigida pelos logs, não uma correção confirmada para o
jogo.

No binário de teste exato (`05619f4a7bc373d3c46a8a7aa55a615d8eb99e7ef0eb0ffe6bdf2a83358ab7d8`),
os probes no A56 passaram:

- Eventos: 8/8 ciclos.
- Triângulo vermelho: PASS; 1.152 pixels vermelhos, 2.944 pretos, 0 incorretos
  e 0 violações de guarda.
- BCn: 16/16 formatos, sem override de `RADV_XCLIPSE_BC_EMULATION`; o log
  confirmou a emulação ativa.

Uma primeira execução exploratória usou um executável BCN com limite 2 para
`bc1s` e marcou `max_delta=4` como falha. Repeti com o mesmo perfil de
tolerância da matriz anterior (4 para os formatos sRGB), que passou 16/16; os
dois logs ficaram preservados. O serviço térmico reportou status 0 antes e
depois. Nenhum teste foi interrompido por temperatura ou bateria.

A candidata está em
`/sdcard/Download/RADV_QUASAR_v0.4.9V_ARIEL_STREAMOUT_TEST.zip`; o SHA-256 foi
verificado no aparelho (`8af05988df641c944302469609e79a0dad0aa719b48951d3d5defa6c533b9f7c`).
O ZIP V anterior continua intacto. Ainda falta importar e testar esta candidata
no Pokémon: o A56 está na tela de bloqueio e o app não pode ser aberto sem o
desbloqueio local. Portanto, o hang do jogo permanece sem correção confirmada.

Evidências desta rodada: [digest do hang](../../dist/a56-xclipse540-validation/v049v/hang-20261214-135508/0100F43008C44000-20261214-135508.digest.txt),
[probe de eventos](../../dist/a56-xclipse540-validation/v049v/streamout-probe-20261214/event-probe.log),
[triângulo](../../dist/a56-xclipse540-validation/v049v/streamout-probe-20261214/triangle.log),
[matriz BCN 16/16](../../dist/a56-xclipse540-validation/v049v/streamout-probe-20261214/bcn16-matched-probe/summary.json),
[temperaturas antes](../../dist/a56-xclipse540-validation/v049v/streamout-probe-20261214/bcn16-matched-probe/thermal-before.txt)
e [depois](../../dist/a56-xclipse540-validation/v049v/streamout-probe-20261214/bcn16-matched-probe/thermal-after.txt),
[manifesto da candidata](../../dist/a56-xclipse540-validation/v049v/streamout-probe-20261214/streamout-candidate-manifest.json).

Como diagnóstico adicional, `vk-dxvk-probe xfb` completou a submissão e não
travou, mas a query retornou 0/8 e 33 valores lidos não coincidiram. Repeti com
o V entregue e com a biblioteca U exata usada como base; ambos deram o mesmo
resultado. Isso não é regressão introduzida pela candidata, mas mostra que esse
probe sintético não valida a captura XFB do A56 e pode apontar um problema
preexistente ou uma diferença no próprio caminho do teste. Ele não reproduz a
partida do Pokémon nem confirma que a barreira evita o hang. Evidências:
[candidata](../../dist/a56-xclipse540-validation/v049v/streamout-probe-20261214/xfb.log),
[V entregue](../../dist/a56-xclipse540-validation/v049v/streamout-probe-20261214/xfb-v-delivered.log)
e [base U](../../dist/a56-xclipse540-validation/v049v/streamout-probe-20261214/xfb-u-base.log).

## Revisão da política de shader prefetch com o Jim

Comparei o caminho do Quasar com o código atual do Jim, release `v1.9.5` (`1fb017b`).
O README atual diz que a Xclipse 540 e os modelos mais novos não fazem CP DMA shader
prefetch por padrão; `RADV_XCLIPSE_NOPF` controla o caminho. O Jim relata que o
driver Samsung também não usa esse prefetch e que ele causou hangs localizados na
940. [README e controles do Jim](https://github.com/JimVulkan/radv-xclipse/blob/1fb017bd6fd0509b82f08463b89b53d05409b35f/README.md)

Na árvore Quasar usada para V, `radv_xclipse_prefetch()` só desabilitava esse
caminho por padrão na Xclipse 940. Para a 540, continuava retornando habilitado.
Isso é uma diferença concreta com a política atual do Jim e um candidato mais
direto para investigar o hang do A56 que a barreira VGT especulativa. Ainda não
prova que o prefetch causou a submissão presa.

Preparei uma candidata separada baseada na U, incluindo a correção de residência
dos eventos já presente na linha V. Agora a Xclipse 540 também inicia com CP DMA
shader prefetch desligado; `RADV_XCLIPSE_PREFETCH=1` ou
`debug.radv_xclipse_prefetch=1` restaura o comportamento anterior para A/B. A
Xclipse 540 foi removida da seleção de `has_streamout_vgt_hang_bug`; o teste
sintético XFB continuou falhando igualmente com U, V e a candidata de streamout,
então essa barreira não ficou na nova candidata.

- [Candidata NOPF](../../dist/a56-xclipse540-validation/v049v/nopf-candidate-20261214/RADV_QUASAR_v0.4.9V_ARIEL_NOPF_TEST.zip), SHA-256
  `38642776ec9b55268c2ff42c1fa3279061a60e506613d7fe1d10a08034b8cc83`.
- Copiada para `/sdcard/Download/RADV_QUASAR_v0.4.9V_ARIEL_NOPF_TEST.zip`; o
  SHA-256 no A56 confere com o arquivo local.
- Biblioteca: `71f59bbcd7a4baa4e387273b0a5cd1ab48b9f4f92fba9bbde8c7a198f07bac36`.
- Build incremental concluído; o ZIP passou na verificação de entradas e CRC.
- O perfil congelado da árvore completa continua indisponível: o guard existente
  encontrou 73 divergências de fonte/perfil.
- Depois desta rodada, o A56 executou a candidata NOPF no Pokémon. O log confirma
  `Quasar_RADV_v0.4.9V_A56_NOPF_test` selecionado e
  `radv: Xclipse 540 shader prefetch=0`; mesmo assim, o jogo repetiu o GPU hang.
  O triângulo/BCn/evento ainda não foram repetidos neste binário exato.
- O log e digest estão no aparelho em
  `/storage/emulated/0/Android/data/dev.nxnative.android.peanuts/files/logs/`
  e correspondem byte a byte aos anexos; SHA-256 do log:
  `1f38535c245626d57ce8cf7d01ae19e3deff4c5461fbe9a0923db89f26b8c80a`.
- Não existe diretório `radv_hang_*` novo. O único dump RADV encontrado é o de
  13:00 já documentado. `last-exit.txt` conserva apenas `state=running`, PID,
  hora de início e nome do log; não traz diagnóstico adicional.

Manifesto: [NOPF candidate](../../dist/a56-xclipse540-validation/v049v/nopf-candidate-20261214/nopf-candidate-manifest.json).

## Revisão complementar do log 13:55

O trace de filas delimita melhor a parada: a submissão 65 terminou e a 66 foi
entregue à fila; o valor concluído permaneceu em 65 enquanto a fence 66 ficou
pendente. Portanto, a evidência aponta para trabalho GPU preso dentro da
submissão 66, não para compilação de pipeline na CPU ou apenas uma queda de FPS.
Antes do hang, os quadros reportados tinham tempos de GPU na faixa de 9,7–24,2
ms. A leitura final registra estado térmico Android 0 e headroom 0,70; não há
temperatura da GPU legível no log.

O aviso único da cópia de `VkFormat 130` aparece na linha 390, bem antes das
capturas de transform feedback e da submissão 66. É um diagnóstico do host
Peanuts sobre uma cópia que precisa de draw; sozinho, não liga essa operação ao
hang posterior nem identifica um defeito que a biblioteca Mesa possa corrigir.
As quatro capturas XFB aparecem antes da parada, mas o log não mostra a
instrução que deixou de avançar. O probe sintético XFB também falha igual nas
bases U e V, então mantenho streamout como pista, sem adicionar o workaround
VGT especulativo à candidata NOPF.

Encontrei um relato público recente de Pokémon Legends: Z-A rodando em outro
Galaxy A56/Xclipse 540 com RADV Xclipse em Handheld 1x e Lossless.dll. O relato
não informa a versão exata do driver, a configuração completa nem inclui log;
serve como evidência de que essa combinação pode funcionar, não como prova de
que a candidata NOPF corrige este hang. [Relato do A56 com Pokémon Z-A](https://www.reddit.com/r/AndroidNativePorts/comments/1yjgo3c/peanuts_native_on_xclipse/)

Conferi ainda o escopo do prefetch no fonte Quasar: o único chamador de
`radv_cs_cp_dma_prefetch()` é a rotina que carrega código de shaders; não há
outro chamador explícito para prefetch de descritores de VBO nesta árvore. A
candidata desliga esse caminho de shader na Xclipse 540, com opt-in para A/B.
Isso aplica a política relevante do Jim ao caminho existente no Quasar, mas não
é uma importação integral do knob do Jim.

O reteste de 19:34 elimina a hipótese de que CP DMA shader prefetch esteja
causando sozinho este hang: estava confirmado em `0` e a mesma submissão falhou.
O resultado foi novamente fence presa (submission 65, frame 65), com 116 draws,
70 clears/copies e zero draws ignorados. O trace avança até a submissão 65 e a
fence 65 permanece sem sinal por 6,1 s. Assim, esta candidata não corrige o
Pokémon; prefetch desativado permanece útil como controle para os próximos A/Bs.
Há uma diferença de um quadro entre os contadores do relatório do host e os do
qtrace: a submissão 65 aparece como frame 65 no resumo do hang e frame 64 no
trace da fila. Não uso esse número isolado para afirmar que os dois testes
pararam no mesmo frame lógico.

O logcat do Android confirma o carregamento da biblioteca Quasar NOPF, o hang e
a saída graciosa do host às 19:34:35. Não encontrei um tombstone ou dump RADV
novo junto da execução; a gravação detalhada da submissão exigiria ativar
`debug.radv_debug=hang` antes de uma próxima reprodução.

Evidência: [log 19:34](../../.codex-attachments/01af0b42-b099-49cc-ada1-ac8ed979420e/79efec81-e88e-4e17-b524-0d5f26ecbd93/0100F43008C44000-20261214-193415.log),
[digest 19:34](../../.codex-attachments/01af0b42-b099-49cc-ada1-ac8ed979420e/24b8c27b-d5d5-46f6-a5fb-330404a69e80/0100F43008C44000-20261214-193415.digest.txt).

## Geometria moderna no A56

O mapa m2 da Xclipse 540 usa o caminho moderno de geometria e streamout no Jim
atual. O Quasar ativava esse caminho somente na 940; na 540, transform feedback
caía no caminho VGT antigo. A candidata ativa `gfx11_ge` na 540, usa memória
compartilhada para contadores de consultas, desliga NGG culling e emprega
wave32 para geometria. `RADV_XCLIPSE_540_MODERN_GE=0` permite comparação.

O teste sintético XFB na biblioteca exata da candidata passou: 8/8 primitivas,
128 bytes e zero erros; a retomada também passou, com 192 bytes e zero erros.
No Jim de referência anterior, o mesmo teste travou a GPU e o kernel registrou
timeout e recuperação: os resultados zero após essa recuperação não representam
um resultado válido de captura. Triângulo vermelho: 1.152 pixels vermelhos,
2.944 pretos, zero erros e zero violações de guarda.

Pokémon Legends: Z-A foi iniciado com a candidata às 21:00 e passou as quatro
capturas que precediam a queda anterior. A execução chegou à seleção de
personagem; o log registrou mais de 1.500 quadros e cerca de 30 FPS. Isso
confirma que o travamento inicial foi superado nesta execução, sem garantir
estabilidade nas cenas posteriores. Status térmico Android 0; AP 38,9 °C,
bateria 30,6 °C, temperatura da GPU não disponível. O modo de diagnóstico
`RADV_DEBUG=hang` foi desativado após a captura anterior.

Pacote de teste em Downloads no A56: `RADV_QUASAR_v0.4.9V_A56_MODERN_GE_TEST.zip`,
SHA-256 `f99d7ba3ad456e0174b3e598e5c812abd0a31d7a81b743fc66a9401abc639be0`.
[Log do jogo](../../dist/a56-xclipse540-validation/v049v/modern-ge-20261214/pokemon-210032.log),
[triângulo](../../dist/a56-xclipse540-validation/v049v/modern-ge-20261214/triangle.log),
[captura da tela](../../dist/a56-xclipse540-validation/v049v/modern-ge-20261214/pokemon-appearance.png).
