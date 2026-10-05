# RDR2 diag1 — primeira falha observável

Base **geom2 / 0001–0025**, sem a camada BCn experimental do geom3.
Acrescenta apenas o recorder existente
[diag3](../../../quasar/radv-integration/mesa-26.3-devel/memsync-diag3-20261002/README.md).
Não acrescenta diag6, `RADV_DEBUG=hang`, split de command buffers, espera
ociosa entre submits, breadcrumbs GPU ou novos flushes. Mantém o workaround
0023 já presente no geom2. **Diagnóstico, não correção do ERR_GFX_STATE.**

O relato local é de falha na entrada de gameplay, após as cutscenes da criação
do primeiro save. A captura de 2026-10-04 confirmou geom2, memória GPU de
4.340.289.536 bytes e contador cumulativo GTO=1. Não registrou o primeiro erro
Vulkan nem o job causador; isso não comprova OOM, BCn ou geometria quebrada.

O recorder guarda submit/waits, BO/VA, contadores Vulkan de memória, estado
do contexto e dependências. Um observador de 1 Hz consulta fences com timeout
zero; o STALL é reportado após 2 s. Não muda o resultado dos ioctls, seus
timeouts, PM4, features ou heaps. Ainda existe custo CPU/I/O de observação;
não afirmar que o timing é idêntico ao geom2.

## Captura no jogo

Importar/selecionar `AMD_RADV_Quasar_v0.2.5_rdr2_diag1.zip` no Ludashi.
Manter o resto das configurações e repetir o mesmo ponto. Não apagar saves
nem caches, nem alterar a versão do DXVK: o caminho investigado é Vulkan.
O banner é `READY version=diag3 baseline=0025`: o recorder é o mesmo,
com uma correção do marcador de base, que anteriormente era fixo em 0019.
O nome do pacote não cria um recorder novo.

Ativo por padrão; `QUASAR_DIAG=0` desativa. Não ligar flags HANG/syncshaders
adicionais nem opções sintéticas `QUASAR_DIAG_SELFTEST_AFTER_CS` no jogo.
Os arquivos saem em TMPDIR por processo; o logcat usa `QUASAR_DIAG`.
Não substitui a camada BCn original nem ativa o companion geom3.

## Replay

```powershell
python quasar/scripts/verify-diag-addon.py <mesa-source> <fresh-report.json> --addon rdr2-diag1 --production-count 25
```

Base e addon verificados separadamente. Este pacote não deve ser promovido
como fix; o próximo teste precisa fornecer a primeira falha e o STALL/forense.
