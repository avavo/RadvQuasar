# Perf6 — auditoria, correção ADPF 0038 e perf6-r1 (2026-10-06)

Pedido: conferir o estado antes de commit/push e responder se perf6 está sem
bugs. Após os achados, o usuário autorizou resolver. Base da revisão: main
`c194ae121`, origin conferido por fetch; árvore inicialmente limpa.

## Estado auditado

- Mesa `26.3.0-devel` / `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`;
  perf6 original contém 0001–0037. Replay contra o source do build:
  **37 patches / 113 arquivos PASS** ([replay37](replay37.json)).
- ZIP original em build/Downloads bate com o manifest: SHA256
  `a58fdf834bdceea5db4106f921bbace332d57b384272751a097f73c4410d0ae0`;
  SO `5207a51d2c83d1a9965b3bdc430760821635c3a5a6032f0aed52f41f46c8647c`.
  Perf2–perf6 estavam compilados, não validados em jogo. Não declarar sem bugs.
- Documentos de entrada paravam no geom8/ASTC. Atualizados com 0033–0038,
  resultados nativos ASTC já existentes e limites; snapshots antigos preservados.
- Canonical `Documents/Quasar` e `Documents/ChatGPT/quasar` são a mesma árvore:
  mirror é junction, sem sincronização/cópia destrutiva.

## Achados e correção

| Classificação | Achado | Resultado |
| --- | --- | --- |
| SUPPORTED por código | ADPF helper detached/infinito, sem closeSession/dlclose/stop no DestroyDevice | 0038: refcount, stop/wake/join, closeSession, dlclose e reset/recriação |
| SUPPORTED por código | ON publicado antes da escrita do timestamp sem lock, concorrendo com presenter | 0038: inicialização e relógio/timestamp sob mutex; APIs ADPF serializadas |
| SUPPORTED por código | Hook no runtime comum sem filtro do modelo | 0038: flag inicial zero (vk_device_init memset), acquire somente no 940 |
| SUPPORTED por código | Falha EPIPE de serviço ignorada após init | 0038: hints desligados/helper encerrado; cleanup na última destruição |
| SUPPORTED por código | Export de delta tratava extra-path existente fora da série como arquivo novo | Verificador inclui blob base antes do replay e suporta through38 |
| OPEN | Frame por submit vazio com fence é heurística; pode contar evento que não é present | Não substituir por nova inferência sem captura; FPS do instrumento precisa controle |
| OPEN | Defeito de cache de estado da rasterização conservativa registrado no 0035 | Não alterado sem teste nativo específico; evita patch especulativo de GPU |

**Não há prova de que os achados ADPF causaram os crashes/hangs anteriores.**
0038 só altera seis caminhos de lifecycle/runtime, não shaders, PM4/flushes,
BCn, descriptors, heap, scratch ou prefetch. Esperas modo1, CBFLUSH all,
DELAY_ALU=0 e ASTC opt-in off são preservados.

## Testes desta revisão

| Controle | Resultado e escopo |
| --- | --- |
| Replay final | **38 patches / 114 arquivos PASS**, base exata, LF normalizado; [JSON](replay38.json) |
| Build ICD | Android AArch64, NDK r29/API34; alvo libvulkan_radeon.so recompilado/linkado. Última fase incremental 33/33 sem diagnóstico nos arquivos novos |
| Contratos host | **25/25 PASS**: ADPF0038, BC0030/31/32. [Log](focused-tests.log) |
| Regressão de ferramentas host | **55/55 PASS**: navegação, logger, GPU report controls, resumos, vertex-prolog/VOPD, image-layout e progresso diag. [Log](fundamental-host-tests.log). Não é execução GPU |
| C real ADPF no S926B | **PASS**: 16 ciclos × 8 presenters × 100 chamadas = 12.800 chamadas concorrentes; duas referências de device por ciclo; rescan e recriação; 19 sessões criadas/fechadas, 21 dlopens descarregados |
| Falhas simuladas | Hints desligados; biblioteca indisponível; símbolo closeSession ausente; createSession recusado; EPIPE em report e em setThreads/rescan. Nenhum report após OFF |
| Serviço/GPU | API libandroid **simulada**, pthreads reais Android; sem hints reais, Vulkan ou submit/GPU. [Log](adpf-lifecycle-device.log) |

O teste compila **o arquivo C real** `vk_xclipse_adpf.c`, não uma reimplementação
do lifecycle. Redireciona somente dlopen/dlsym/dlclose e relógio ao harness.
Serviço real, novos caminhos dot-product do 0036, regras de scheduling,
cache persistente entre lançamentos, frametimes/FPS e regressão gráfica do
candidato continuam **NOT TESTED**. Não executar testes GPU com jogo aberto.
Grow-test permanece suspenso.

Build do teste: `quasar/scripts/build-adpf-lifecycle-test.ps1 -MesaSource <mesa>
-Output <new-dir>`. No aparelho: `timeout 30 ./adpf-lifecycle-device`.
Nada foi instalado/selecionado no launcher; nenhuma propriedade/configuração
de Wine/FEX/clocks foi alterada nesta revisão.

## Evidência anterior, sem transferência de PASS

- Geom8: BCn 540/540 e geometria 10/10 nativos; 219/220 arquivos históricos
  (diferença somente na prancha BC ampliada). Não é regressão executada do perf6-r1.
- ASTC astc1: sampling UNORM 4/4; transcode BC4/5/7 executa com perda prevista.
  Qualidade BC7 não aprovada, sRGB/mips/arrays/estado compute em aberto.
  [Execução](../2026-10-05-astc-device-32/RESULTS.md).
- RDR2 observado com astc1 não ativou ASTC e usou WRAPPER_EMULATE_BCN=3.
  Seu visual não testa a decodificação interna nem o transcode.
- Perf1: ERR_GFX_STATE relatado, primeiro VkResult causal não capturado.
  Ausência de dreno PWS é achado de código, não prova causal do erro;
  MEMGUARD/OOM também não comprovados naquele diálogo.
- OOM Java de 06/10 com trace:vulkan é assinatura separada;
  baixa ocupação/clocks sugere CPU/Wine/FEX, não refuta custo do driver.
- Cache de IB: flag CACHEABLE só tem definição/testes em src/, sem atribuição;
  não está ativado, nem recebe ganho de FPS presumido.
- Vulkan1.4 medido anteriormente; 227 extensões uniformes/CTS ainda OPEN.

## Entrega

[perf6-r1](../../../../packages/quasar940-adrenotools/perf6-r1/README.md) =
perf6 + 0038, nome/hash novos. ZIP original não sobrescrito. Novo pacote
contém meta.json, SO e licença ASTC, bytes internos verificados contra originais.
[Manifest](package-manifest.json):

- ZIP: 4.424.769 bytes, SHA256 `122360276a766b8255695bbb75625d4461321907b282f7b346b8aff8d935e044`.
- SO: 18.357.008 bytes, SHA256 `de14d590a2003d871d549c27b180662d671d3e319c63f077a784871fac6cdb01`.
- Downloads PC: `AMD_RADV_Quasar_v0.2.5_perf6-r1.zip`; experimental, não aprovado
  como release/jogo/FPS. Arquivos privados/builds/ZIP/SO não entram no Git.

Auditoria de navegação: 33 entradas e 377 documentos próprios,
nenhum alvo local quebrado. [JSON](navigation.json); não verifica
URLs externas/âncoras nem conteúdo dos gitlinks de terceiros.

Conclusão: defeitos ADPF identificados foram corrigidos e testados no escopo
descrito. **Não é uma declaração de ausência geral de bugs.** Próximo controle:
mesmo jogo/configuração, defaults seguros; validar serviço real/cache persistente,
estabilidade/visual e FPS antes de novos knobs ou promoção.
