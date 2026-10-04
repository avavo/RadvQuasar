# Estado vigente do Quasar

Atualizado em 2026-10-04. Resumo de continuidade; marcos em
[PORT_STATUS](../PORT_STATUS.md). Resultados datados são snapshots de suas execuções.

## Base e pacotes

Mesa `26.3.0-devel` / `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.
Graphics usa **RADV → NIR → ACO**. O backend próprio NIR/XIR/Quasar continua
compute restrito, opt-in e fail-closed: [matriz](../quasar/docs/compute-matrix.md).

| Entrega | Composição e limite |
| --- | --- |
| Série consolidada | 0001–0022, alvo do verificador padrão |
| v0.2.3 / visual5 | Série + propostas 0023 (hang) e 0024 (BCn/driverID); Cuphead validado no S926B |
| **v0.2.5-geom1** | **visual5 + proposta 0025**; sondas no S926B, **jogos NOT TESTED** |

Proposta fora da lista padrão não significa ausência do patch no ZIP.
[Build](../quasar/BUILDING.md) · [série](../quasar/radv-integration/mesa-26.3-devel/README.md) ·
[pacotes](../packages/quasar940-adrenotools/README.md).

## Trabalho ativo: 0.2.5, primeira etapa de geometria

O 940 permanece classificado como GFX10_3 no port, mas os caminhos exercitados
do geometry engine exigem tratamento GFX11: NGG, streamout, contadores em
memória e ponteiros de rings HS/GS. O 0025 seleciona esses caminhos e wave32
nos estágios de geometria; não converte todo o dispositivo em GFX11.

- **PROVEN nas sondas:** XFB/resume, GS simples, tessellation simples/com XFB,
  tess+GS pequeno, DrawAuto e queries exercitadas. DXVK/P7.2: **9/9 PASS**.
- Geometria: **8/10 PASS**, sem mudança nos contadores GPU monitorados; visual5
  tinha 0/10, com mudança de contadores em oito casos. Stock pula `primgen`
  por ausência da extensão; nesse caso o controle é o gabarito, não o stock.
- Regressão: **220/220 iguais à referência Quasar 0019**, além dos controles
  de triângulo/imports/AHB/memória registrados. Não significa 220/220 Samsung:
  a comparação histórica contra Samsung é 210/220.
- **OPEN:** GS com dois streams em wave32 (dados e query0 incorretos) e
  tess+GS instanciado com `invocations × max_vertices > 256` (dados incorretos).
- **NOT TESTED:** jogos/FPS com geom1, mesh/task, DX12 e Vulkan em geral, CTS.

`RADV_XCLIPSE_GE_WAVE64=1` é **controle diagnóstico, não fallback seguro**:
ajuda no caso de dois streams, mas GS com rasterização pode voltar a travar.
Não recomendar como configuração geral de jogos.

[Causas, arquivos e limites do 0025](../quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md) ·
[evidência e logs](../data/devices/SM-S926B/2026-10-04-geometry-0025-15/RESULTS.md).

## Resultados anteriores preservados

**0.2.3 Cuphead visual: causa PROVEN, resolvido no pacote visual5.** A camada
BCn antiga troca BC3 por RGBA8, mas deixa o upload `CopyBufferToImage2` passar
sem descompressão. O 0024 reporta driverID Samsung sob o Wrapper para manter
BC1–BC3 nativos, como no stock. O jogo ficou correto no Ludashi de fábrica;
220/220 preservados. [Resultado](../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).

**Hang:** 0023 é workaround de partial flush, não causa física isolada.
Há nove minutos de GTA SA/S721B no relato do colaborador e cerca de seis
minutos de Cuphead/S926B com visual5, sem DEVICE_LOST e sem diag6.
Essas janelas não comprovam estabilidade ilimitada nem validam o geom1 em jogos.
Diag6 e visual1–4 são instrumentos históricos da investigação.

**0.2.4:** o roadmap registra relato do usuário de que os jogos previstos
funcionaram com o ID Samsung. Isso não é cobertura nativa completa: BC4–BC7
e o alias KHR da camada antiga continuam limites separados.
[Investigação Cuphead](investigations/cuphead-0.2.3/README.md) · [roadmap](../ROADMAP.md).

## Continuidade e manutenção

Canônico: `C:/Users/usuario/Documents/Quasar`. O mirror
`C:/Users/usuario/Documents/ChatGPT/quasar` é junction para o mesmo checkout;
código, docs e Git são os mesmos. Não criar sincronização por cópia.

Esta atualização revisa código/evidências existentes e documentação; não
executa novos testes GPU nem altera configurações do telefone.
[Mapa](repository-layout.md) · [índice](README.md) ·
[histórico](../archive/documentation/status/current-status-through-2026-10-02.md).
