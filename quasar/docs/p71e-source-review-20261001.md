# P7.1e / 0017 — confirmação do fix de memória e revisão da fonte

Atualizado em 2026-10-01 após o PR #4, merge `caa270d81`.
Revisão documental e de código; nenhum novo build, teste GPU ou patch nesta rodada.

**Posterior à revisão:** série atual **0001–0018**, preservando esta política
p71e/0017 e RMILAYOUT/0016. 0018 corrige import FD na janela GPU 32-bit,
PROVEN nativamente no S926B. GTA SA retestado: FAIL com descriptor buffers
ativos e efetivamente desligados; sem ganho de FPS/gameplay atribuído ao fix.
[Evidência posterior](../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md).

**Rodada seguinte:** opaque/off também FAIL no GTA / 0018. Addon diag1
separado instrumenta submit/sync/device loss, sem modificar esta política.
Compilação/replay/parser e logger CPU/coletor no S926B PASS; execução ICD/GTA
diagnóstico NOT TESTED.
[Resultado e coleta da primeira falha](../../data/devices/SM-S926B/2026-10-01-gta-diag1-04/RESULTS.md).

## Resultado e atribuição

O ganho de TestD3D x86/DX9 em `auto` é atribuído ao **fix de memória p71e de
Soula, incorporado na série atual pelo 0017**. A política impede que o Wrapper use
dma-buf estrangeiro/AHB host-visible e deixa disponível o caminho opaque com
BOs nativos. A evidência de desempenho favorece esse mecanismo portado;
não constitui medição de FPS do binário 0017.

A medição registrada pelo colaborador foi no **SM-S721B / Xclipse 940**,
com ICD p71e original, GameNative, contêiner Bionic, `wrapper-gamenative`,
**Proton 10.0 ARM64EC, DXVK 2.7.1 e Memory Resource Type = auto**:
1,6 fps/p95 ~640 ms antes, **55–60 fps/p95 ~19 ms, GPU 22–48%** depois.
O log registra a recusa do exporter `system-uncached`.
[Relatório do teste](../../data/devices/SM-S721B/2026-09-29-level2-gamenative/RESULTS.md).

| Alegação | Estado | Escopo da evidência |
| --- | --- | --- |
| Fix p71e elimina a lentidão de `auto` no TestD3D x86 | PROVEN no teste relatado | p71e original, S721B, configuração acima |
| Política principal de memória do p71e portado no 0017 | IMPLEMENTED / PROVEN nos casos medidos | comparação de fonte e A/B de API/GPU no S926B |
| GTA SA x86 com 0017/r2 no S926B | TESTED / FAIL neste cenário | imagem inicial, device loss em dois lançamentos; Samsung capturado mantém frames após reset na janela |
| FPS estável/compatibilidade geral do ZIP 0017 | NOT PROVEN | counters iniciais não provam gameplay; Winlator não testado |

O PR adiciona o relato de FPS, dois relatórios de regressão e a fonte original;
não adiciona nova captura bruta de FPS. Esta revisão não repetiu a medição do
colaborador. TestD3D é um workload de teste, não prova de GTA SA nem de todos os
jogos de 32 bits. O ICD continua **ELF64 AArch64**; execução x86 depende da
camada Wine/Wrapper, não de um novo ICD de 32 bits.

## Fonte original agora disponível

[`p71e-original-source.diff`](../radv-integration/mesa-26.3-devel/p71f-memory-policy-20261001/p71e-original-source.diff)
foi publicado contra a árvore com **0001–0015, sem nosso 0016/RMILAYOUT**.
Seu cabeçalho histórico chama a alteração de "0016", mas esse número não é
o 0016 da série atual. É **referência, fora da série de aplicação**.

A série baseline desta revisão era **0001–0017** sobre Mesa `26.3.0-devel`, commit
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`. Não aplicar o diff original sobre
ela nem substituir o ICD atual pelo antigo: o 0017 preserva `RMILAYOUT=1`,
enquanto o p71e recebido usa 0.

A política principal coincide no 940 padrão: recusa de foreign DMA_BUF antes
de PRIME, máscara sem HOST_VISIBLE, recusa de import DMA_BUF/AHB e export
AHB host-visible, opaque preservado e variável de ambiente com prioridade
sobre propriedade Android. **Não são fontes nem binários idênticos.**

| Ponto | p71e original | 0017 ativo | Consequência da revisão |
| --- | --- | --- | --- |
| Gate de dispositivo | `gfx11_shader_core` | `AC_XCLIPSE_940` | 0017 restringe o escopo ao alvo; outros modelos/configurações não provados |
| Máscara importável | complemento de HOST_VISIBLE | tipos existentes menos HOST_VISIBLE | mesmos bits medidos no S926B; não equivalência de todas as máscaras possíveis |
| Fallback do FD nativo | exclui também tipos 32-bit/protected | usa a máscara importável inteira | ambos retornaram `0x148` no S926B; outros layouts precisam teste |
| Gate de alocação | depois de zero-size, dispensa `is_internal` | antes de zero-size, sem dispensa | edge cases não cobertos pela equivalência medida |
| Leitura de exporter | `open/read`, até 1023 bytes | `fopen/fgets/sscanf`, linhas de 256 bytes | nomes usuais coincidem; parsing extremo e caso não Linux diferem |
| Recusa e aviso | `static bool`; não zera bits na recusa | aviso atômico; bits zerados | diferença de implementação, sem regressão observada nos probes |

Essas diferenças são **ANALYZED**, não novos bugs demonstrados. Não há
evidência nesta revisão que justifique reverter 0017 ou o layout gráfico.

## Regressão preservada e limites

No S721B, p71e × p71b = **220/220**, p71e × stock = **210/220**, ABI `9/3/0`,
P6 `35/2/0`; `vk_ahb_probe` = 22 PASS / 3 FAIL, com recusas de T5/T7 previstas
pela política. [Entre ICDs](../../data/devices/SM-S721B/2026-09-29-level2-gamenative/report-p71b-vs-p71e.md),
[contra stock](../../data/devices/SM-S721B/2026-09-29-level2-gamenative/report-p71e.md).

No S926B, 0017 × 0016 = **220/220**, contra stock = **210/220**, triângulo
10/10, AHB direct/blit 14/14, opaque placed CPU↔GPU e DMA_BUF nativo roundtrip
PASS, ABI `9/3/0`, P6 `35/2/0`. São harnesses distintos do `vk_ahb_probe` do
S721B; 14/14 e 22/3 não devem ser comparados como uma mesma bateria.
[Evidência 0017](../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md).

O fix de memória não fecha P7.2: TF/counter/query e compute-image padrão
continuam falhando nos probes nativos; wave64 explícita passa nos quatro
casos de imagem. Não amplia o compiler de compute Quasar, não implementa
WSI Android direto e não prova compatibilidade Winlator.
[Matriz DXVK](dxvk-compatibility.md).

## GTA SA / ZIP no S926B: diagnóstico separado

> Atualização posterior: com Proton 10 ARM64EC-2 / DXVK 2.7.1 GPLAsync o
> Wine inicia, o jogo mostra imagem 3D e depois congela. DXVK info confirma
> device loss em dois lançamentos; Samsung capturado mantém frames após reset.
> Present/BadImplementation existe nos dois. Descriptor buffers: Quasar=1,
> Samsung=0; desativação isolada ainda NOT TESTED. **TESTED / FAIL**, causa OPEN;
> não atribuir esta falha ao erro antigo de Wine abaixo.
> [Novo diagnóstico A/B](../../data/devices/SM-S926B/2026-10-01-gta-sa-dxvk-info-02/RESULTS.md).

O ZIP do usuário `AMD_RADV_Quasar_v0.1.7.zip`, antes da revisão de pacote r2,
contém `meta.json` e
`vulkan.quasar.so` na raiz; `libraryName` corresponde ao arquivo, API mínima 34.
O SO é byte-idêntico ao stripped 0017 entregue:

- ZIP SHA-256: `66b8b88dc5108f2cd0e031c5b7f62ed70a1757c2d082a03e9ad116637f69de73`.
- SO SHA-256: `2bd05c94345446378f144d68e8823413e77ccb402704b58c1e43e8279cd687be`.

Depois, a pedido do usuário, o ZIP em Downloads foi reempacotado com nome
interno `Quasar-v0.1.7-0017-r2` e versão de pacote 2. SO inalterado; original
preservado em backup. [Pacote vigente, metadados e novo hash](../../packages/quasar940-adrenotools/README.md).
Essa atualização não altera os resultados nem instala o driver no telefone.

Na tentativa de 2026-10-01, GameNative selecionou `wine-9.2-x86_64` e
DXVK async-1.10.3, uma configuração diferente do teste confirmado no S721B.
Trecho sanitizado do logcat local:

```text
Wine version is: wine-9.2-x86_64
[BOX64] Error: File is not found. (wine)
Guest program terminated with status: 255
```

A falha ocorre na busca/execução do Wine, **antes de iniciar o jogo/Vulkan**;
não comprova defeito no ICD nem identifica por si só por que o Wine não foi
encontrado. O log também mostra extração do asset `adrenotools-Quasar.tzst`
sob o ID `Quasar`: nome/caminho não provam que o SO instalado tem o hash do
0017. Logs completos ficaram nos outputs locais ignorados, sem publicação de
configuração privada; acima estão apenas as linhas relevantes ao diagnóstico.

Plano da primeira tentativa: resolver seleção/instalação do Wine, identificar o SO
realmente carregado, registrar versões do Wrapper/DXVK/Wine e comparar
`auto` × `opaque` no mesmo workload. Só então registrar FPS do 0017/GTA SA
no S926B. Nenhuma instalação ou configuração de app foi alterada nesta revisão.
O plano vigente começa pelo A/B com descriptor buffers desligados; auto/opaque
vem depois, separadamente. Samsung/logs DXVK já foram capturados; a execução
deixou de ser NOT TESTED, mas não há correção ou FPS estável comprovado.
