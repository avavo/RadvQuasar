# 0022 — vertex prolog/GPL; prioridade: parar o hang

SM-S926B / Xclipse940 / Android16 / ADB sem root. Mesa26.3.0-devel base
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`. O usuário priorizou estabilidade.
Cuphead0020/0021 continuam **TESTED / FAIL**; nenhum jogo foi aberto por nós.
Todos os probes desta rodada recusam Cuphead/GTA via COMM, usam timeout finito
e param se os contadores de erro mudarem. Nenhum TDR novo: GTO214/GPF0.

## Defeito isolado e correção

Os dois geradores de descriptor de vertex input usados por VS prologs
selecionavam formatos por `gfx_level` (GFX10_3 no 940), não `desc_gfx_level`
(GFX11). 0022 troca apenas a tabela em `radv_CmdSetVertexInputEXT` e
`radv_pipeline_init_vertex_input_state`; PM4, sincronização, shader codegen,
timeout e flags de capabilities não mudam.

| Variante | Static | Dynamic input | GPL com input estático |
| --- | --- | --- | --- |
| Samsung | PASS | PASS | PASS |
| 0021 | PASS | FAIL, frame preto | FAIL, frame preto |
| 0021 + só tabela dynamic | PASS | PASS | FAIL, frame preto |
| 0022, ambas as tabelas | PASS | PASS | PASS |

Probes: float4 position/color, fullscreen triangle 128×128 RGBA8, vertex buffer
offset256, stride32/offset0 e stride36/offset4. O segundo é desalinhado em
relação ao vetor de 16 bytes, **mas alinhado ao componente de 4 bytes**.
GPL usa quatro libraries separadas e link, não apenas extensão habilitada.
Cada caso válido lê pixels e guardas após 1 draw e depois 512 draws.
Samsung/0022: 24 readbacks PASS (12 por variante), wrong=0/guard_violations=0.
Os controles negativos têm wrong=16384, first=0xff000000, guardas intactas.
Todos concluem o fence; **não são reproduções de hang**.

Um primeiro teste com stride37/offset1 era inválido sem legacyVertexAttributes:
a [especificação de vertex input](https://docs.vulkan.org/spec/latest/chapters/fxvertex.html)
exige alinhamento ao componente. Seu FAIL foi descartado, não virou prova de bug.
Um runner foi executado com binário antigo após erro de compilação e retornou
usage=2 para GPL; também excluído. A compilação foi corrigida e o runner válido
usa o binário com argumento `library` e hash no build manifest.

[Raw A/B](raw/vertex/) · [verificador](vertex-verification.json) ·
[build do probe](vertex-build-manifest.json). O verificador também exige os
controles negativos, o fix parcial e counters estáveis. Seis testes host do
verificador, mais treze de layout/VOPD: 19/19 PASS.

## Regressão 0022 puro

- **220/220** readbacks byte-identical à referência0019, diff=0/missing=0;
  mesmo número de outputs. O vkscenes foi recompilado com os novos helpers,
  static é o default, globals de extensões/feature permanecem zero.
- Triângulo3/3, imports opaque/nativeDMA PASS; AHB14/14.
- Memória: quatro rounds, 256MiB residentes, load/store/copy/sample,
  wrong=0/guard_violations=0. GPU bytes após destruir device=163840, como antes.
- Compute robust/null buffer/texel/image + descriptor_array_dynamic:
  14/14 PASS, padrão e wave64. Raw inicialmente ficou no telefone por desconexão;
  depois de reconectar foi [capturado e conferido](raw/compute22/), zero erros/guardas,
  counters before/after idênticos.
- ABI/P6 anteriores não foram rerodados nesta rodada; não promover a evidência
  histórica9/3/0 e35/2/0 a nova execução. TF/XFB conhecido FAIL não foi repetido.

[Logs e counters](raw/regression22/) · [hashes dos 220 readbacks](graphics22-readback-manifest.json).
Buffers binários integrais permanecem no build ignorado, não no histórico Git.
Replay produção22/104 PASS em [manifest](replay22-final.json).

## Limite sobre o jogo

O log do Cuphead0021 habilita `VK_EXT_graphics_pipeline_library`, tornando
o caminho GPL relevante. Isso **não prova que o draw que travou usou prolog**,
nem que descriptors incorretos causaram o timeout. 0022 corrige um defeito real
nativo; o objetivo "Cuphead parar de travar" continua **NOT PROVEN**.
Cuphead0022: **TESTED / FAIL**, descrito abaixo. GTA0022 NOT TESTED.
Corrupção constante do jogo também pendente; não há readback do jogo neste teste.
Não apagar cache, não alterar configurações de Wine/DXVK/Wrapper, não elevar timeout.

## Cuphead0022 — falha posterior à entrega

Usuário instalou o ZIP enviado e relatou "travou mais rápido ainda".
Cuphead PID14243, launcher13059, DXVKv2.3-1-gplasync/Proton11.0-2-arm64ec-1.
`/proc/14243/maps` confirma0022; SO instalado SHA256
`10da4271c0b75d4378d0cc07cdbb74bd69cd7b931f2c700893c245726f958e4f`.
Header18:13:51.247; fences GFX sem sinal18:15:03.183, acquireFence18:15:03.184;
primeiro DEVICE_LOST18:15:05.242 (quatro no total), **GTO214→215, GPF0**.
Outra fence GFX aparece no compositor; registradores/fences globais não atribuem
o timeout a outro processo. Sem recorder na produção, CS culpado ainda UNKNOWN.

Header→loss73,995s, contra67,902s no0021 e108,859s no0020. Isso não cronometra
o avanço do menu ao ponto de gameplay, portanto não contradiz o relato nem
prova regressão controlada do tempo de travamento. **Hang do Cuphead não resolvido**.
Snapshot18:15:57: 2.495.160.320B/93BOs, todos populated, um contexto, processo
vivo/sleeping. VmSwap410804KiB é RAM, não GPU swap. Snapshot pós-falha não exclui
pressão/reclaim anterior, mas tampouco prova leak/OOM como causa.

Nenhum probe junto com o jogo; usuário encerrou depois da captura.
[Resumo do lançamento](capture0022/launch-summary.json),
[snapshot escopado](capture0022/device-summary.json),
[fences e erros](capture0022/failure-excerpt.log).
Raw integral em output privado ignorado `build-gta-diag-capture-visual-0022-20261002-stall-05`;
guest SHA256 `010ace0b4f26694ab99aa9ee7fda7bb8161845c2c590016e74810fa50ff1dc6e`.
ENV/path pessoal não publicados. A tentativa posterior de salvar `/proc` ocorreu
após encerrar e encontrou o PID ausente; o resumo usa a observação anterior
com processo vivo, não esse arquivo posterior. GTA0022 **NOT TESTED**.

## Variante diag5-prolog

0022 + recorderdiag3 + delta de clock/reset/prolog, **fora da produção**.
Replay22+2/112 PASS em [manifest](replay-diag5.json); build/link NDK29/API34 PASS.
Banner `diag5-prolog`, baseline0022. Eventos `vs.prolog.bind` permitem confirmar
o uso real no histórico do fault; STALL_CTX consulta reset antes do guard perder
o device. As duas idades de CS agora leem o relógio sob o lock correspondente,
evitando o underflow observado nos logs antigos.

Mantém user fence gráfico e guards de produção; não aplica avail nem UF0.
Não grava bytes de shaders/IB: ainda haverá limite para atribuir o job culpado.
**Atualização posterior:** ADB reconectado, diag5 logger CPU on/off PASS
(403file/384tail/16faults), seis vertex cases e220/AHB/memória PASS com logger
ativo, GTO215 estável. Primeiro ensaio de staging incompleto foi excluído;
repetição em diretório novo passou. **Game diag5 NOT TESTED**. Diag6 agora
acrescenta trace GPU/mainIB/shaders; não confundir os controles com hang real.
[Resultados novos e captura necessária](../2026-10-02-gpu-report-12/RESULTS.md).

## Exploração BCn, anterior à mudança de prioridade

Novo vk-bcn-pattern-probe: BC1/2/3/4/5/7, tight128×128, padded257×129 com
offset256/row stride em blocos, mip selecionado3; seletores/alpha/endpoints
variados, BC7 cobrindo oito modos válidos. Oracle CPU Mesa para BC7, decoders
CPU dos demais, tolerância1 por canal, guardas e fence finito.

WrapperSamsung: BC1/2/3 tiveram max_delta2 (9 casos fora da tolerância),
BC4/5 max_delta1, BC7 delta0. **Não rotular stock18/18 PASS** nem culpar driver
por essas diferenças pequenas sem estudar rounding do oracle. WrapperQuasar0021
observado18/18 PASS, BC7 delta0, sem timeout novo. Logs/rawRGBA ficaram no app;
pull pendente por ADB ausente. Não é prova de shaders/texturas reais do Cuphead,
cache hit ou solução do hang; sem nova investigação visual depois da prioridade.
[Build reproduzível atual](bcn-build-manifest.json); este rebuild host ainda
não foi enviado/executado. A primeira execução usou build anterior da mesma ferramenta.

## Próximo teste / entrega

**Atualização de entrega:** ADB reconectado (serialRQCWC05E23D); ZIP0022 inteiro
enviado para `/sdcard/Download/AMD_RADV_Quasar_v0.2.2.zip`, hash conferido:
`740ffd372c2e1f9f49c5fc761c5a07121975ac7cffb236617516cb0eb90ecd1c`.
4.387.468 bytes; SO18.261.544 bytes, SHA256
`10da4271c0b75d4378d0cc07cdbb74bd69cd7b931f2c700893c245726f958e4f`,
BuildID8be2934c153ca1a6113f14dfe533d4bbcdc6af0c. ZIP apenas meta.json/SO na raiz.
[Manifest dos dois artefatos](artifact-manifest.json). Diag5 ZIP no PC, não instalado
para gameplay: controles nativos posteriores PASS, como registrado acima.
Diag6 sucessor enviado separadamente; jogo ainda NOT TESTED. Nenhum driver selecionado por nós.

0022 puro e controles nativos diag5/diag6 validados. O teste0022 puro já falhou;
diag6 é captura, não enviar outra build como
"fix do Cuphead" sem contraprova. Precisamos identificar comando/shader/dependência
no momento do hang. Conferir SO real por maps/hash e parar probes enquanto
qualquer jogo estiver aberto. O caminho builtin RADV_DEBUG=hang,noumr adiciona
breadcrumbs/dump, mas serializa submits e pode abortar no hang: só diagnóstico,
nunca correção ou teste idêntico de desempenho. Controles positivos pendentes
de artefato real do jogo; sem UMR/dmesg rootless, waves/PC permanecem indisponíveis.

Documentos/código alinhados pela junction ChatGPT/quasar→Quasar.
Sem commit/push novo nesta rodada; preservar alterações anteriores.
