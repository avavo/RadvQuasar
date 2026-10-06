# Cuphead upload1 — captura limitada da origem BC3

**Histórico desativado em 06/10.** O usuário interrompeu a investigação e
solicitou retirada dos addons e 0030–0039. Perfil ativo:
[perf-restored](../../../../packages/quasar940-adrenotools/perf-restored/README.md),
desempenho/identidade recolocados, BCn/ASTC recentes continuam fora.
Não reaplicar este addon automaticamente; variantes upload/draw estão
preservadas somente para reprodução da evidência já coletada.

Addon de diagnóstico sobre **0001–0039**, não patch 0040. Não altera shader,
formato, descriptors, comando GPU ou sincronização. Usar somente para esta
investigação; **não é um fix visual nem pacote de benchmark**.

## Motivo

O perf6-r2 corrigiu o predicado da camada BCn no reproducer, mas o Cuphead
continua corrompido. BC3 nativo está confirmado no log. BC3 1024×512 e
A8 até 2048×2048 passam nos testes simples. A próxima variável é o conteúdo
real que o jogo envia, não outra alteração especulativa do pipeline.

## Limites da captura

Único arquivo Mesa: `src/amd/vulkan/meta/radv_meta_copy.c`. No 940, intercepta
a gravação de cópia para BC3_UNORM, mip zero, uma camada, origem zero e
extent 1024×512×1. Exige BO não virtual já mapeado na CPU e TMPDIR sob
`/data/`. Não faz map/unmap adicional. Valida offset de binding, offset de
buffer, stride e span contra os dois tamanhos (buffer Vulkan e BO).

Até quatro capturas por processo, cada uma com 524.288 bytes canônicos
(128 linhas de blocos × 4096 bytes). Diretório privado 0700 e arquivos
0600/O_EXCL. Trata writes parciais e EINTR; `complete=0` não serve como
entrada válida. Log `CUPHEAD_UPLOAD` registra caminho, offsets, stride e
família de fila. O addon pode capturar qualquer processo que satisfaça
esses critérios; o nome Cuphead não é um filtro de executável.

**Limitação temporal:** snapshot durante a gravação, antes do submit. Se o
aplicativo preencher o buffer depois da gravação, os bytes capturados podem
não ser os consumidos pela GPU. Um resultado divergente exige confirmação
adicional, não prova automática contra o jogo. A escrita CPU de até 2 MiB
pode alterar timing; melhoria/piora de hang neste pacote não isola sua causa.

**Privacidade:** bytes de assets do jogo ficam apenas em `quasar/build-*`
ignorado e no cache privado da app. Não publicar blocos/texturas em Git.
Logs públicos limitam-se aos testes de padrões gerados pelo projeto.

## Replay e validação

```powershell
python quasar/scripts/verify-diag-addon.py <mesa-source> <replay.json> --addon cuphead-upload1 --production-count 39
```

Replay **39 produção + 1 addon / 114 arquivos PASS**, build Android PASS.
Sonda BC3 1024×512: saída byte-exata Samsung, guards zero e contadores SGPU
estáveis. A origem conhecida e o arquivo capturado são byte-exatos; isso
valida o recorder neste caso, não o momento do upload no jogo.
[Resultados](../../../../data/devices/SM-S926B/2026-10-06-cuphead-upload-36/RESULTS.md).

Para replay dos blocos reais, `vk-bcn-pattern-probe` aceita
`BCN_INPUT_BLOCKS=<arquivo>` somente em BC3_UNORM / variante `cuphead`,
com tamanho exato. O runner recusa Cuphead aberto e executa apenas legacy/core,
nunca o alias KHR conhecido como inseguro na camada antiga.

## Upload2 — metadados sem alterar descriptors

`upload-state.patch` é o addon completo upload1 + logging de imagens/views;
aplicar **no lugar**, não em cima, de `upload-capture.patch`. Produção 39.
Segundo arquivo: `radv_image_view.c`. Registra até 160 views BC3 1024×512
criadas pelo cliente, com formato/componentes/range e oito palavras do
descriptor. A linha de upload registra também flags/usage/sharing/mips/VA e
swizzle. Não escreve descriptors, não altera como os recursos são ligados.

Não prova qual view foi consumida pelo draw: é contexto para a próxima
reprodução. Capturas reais upload1, BC3 em compute/offsets e A8/R8 passaram;
por isso um novo patch gráfico sem esse estado seria especulação.

```powershell
python quasar/scripts/verify-diag-addon.py <mesa-source> <replay.json> --addon cuphead-upload2 --production-count 39
```

Replay/build PASS; captura conhecida por compute exata e pixels iguais
Samsung. Privacidade e limitação temporal do upload1 continuam valendo.

## Draw1 — recurso ligado no draw, não apenas view criada

`draw-capture.patch` substitui upload2 inteiro sobre produção 39. Reaproveita
o método de visual2/3/4 sem transportar diag6/skip nem mexer no caminho GPU.
Até 96 grupos PS/VS (não draw único) com snapshot inicial, SPIR-V/código,
descriptors e UBOs existentes. Registros limitados de buffers/views são
removidos antes de destruir objetos. Buffers virtuais ou não mapeados não
produzem UBO; bounds conferem buffer e BO. Não cobre dynamic UBO/descriptor
heaps e não afirma recuperar todos os estados por grupo.

Até quatro imagens BC3 1024×512 ligadas via descriptor podem ter os bytes
tiled lidos. Exige BO não virtual até 64 MiB, imagem até 4 MiB, bindings
válidos e idle não bloqueante (timeout zero); até 16 tentativas/view.
Mmap PROT_READ temporário, sem buffer_map/unmap do driver ou escrita GPU.
32 MiB no total de blobs; arquivos 0600/O_EXCL em diretório 0700.
Snapshots ainda são anteriores ao submit e não equivalem a pixels consumidos
por um draw concluído. Capture off: `CUPHEAD_DRAW_CAPTURE=0`.

```powershell
python quasar/scripts/verify-diag-addon.py <mesa-source> <replay.json> --addon cuphead-draw1 --production-count 39
```

Replay 39+1/116 arquivos, build e recorder conhecidos PASS: raw tiled exato
contra imagem completa mapeada pela sonda, SPIR-V/UBOs capturados e sete
passes históricos corretos. Emissão de logs/debug altera custo CPU/timing.
O jogo/upload2 continua FAIL; draw1 aguarda carregamento confirmado.
