# Quasar v0.1.8-diag1 — diagnóstico, não correção de gameplay

**Uso no Ludashi:** Cuphead posteriormente **TESTED / FAIL** com este pacote,
first fault sync.materialize ETIME ~5,08 s. GTA com diag1 ainda NOT TESTED.
Próximo pacote é [diag2/0019](../0019-diag2/README.md), fix de pool provado
nativamente, gameplay/visual pendentes. Preservar auto/BCn=3/runtime, só ICD.
Após falhar, coletar com `./quasar/scripts/collect-gta-diag.ps1 -Package com.ludashi.benchmark`.
O default do coletor continua GameNative; não mistura UIDs entre os dois apps.
[Teste do 0018 puro e imagens](../../../data/devices/SM-S926B/2026-10-01-winlator-games-05/RESULTS.md).

ID **Quasar-v0.1.8-diag1**, API mínima 34, ARM64. Base Mesa
26.3.0-devel `e1f3f372` + 0001–0018 + addon diagnóstico separado.
Autores Avavo/Soula. [Metadados](meta.json); [fonte e uso](../../../quasar/radv-integration/mesa-26.3-devel/gta-diag1-20261001/README.md).

ZIP local: `C:/Users/usuario/Downloads/AMD_RADV_Quasar_v0.1.8-diag1.zip`.
Também copiado para `Download/AMD_RADV_Quasar_v0.1.8-diag1.zip` no aparelho,
SHA idêntico. Não foi instalado/selecionado automaticamente.
Não substitui `AMD_RADV_Quasar_v0.1.8.zip` nem 0.1.7/r2.
Reaberto: apenas `meta.json` e `vulkan.quasar.so` na raiz, JSON válido,
SO de hash igual ao output stripped; ELF AArch64, dependências Android,
sem dependência dinâmica de libdrm. Binários são outputs ignorados.

| Artefato | Bytes | SHA-256 |
| --- | --- | --- |
| ZIP | 4389720 | `2088ef5482689bd450e8ea81b31885ae5b8bea893c38b9afe23042c675d188e1` |
| SO stripped | 18266984 | `509b3ee8f391a4ae63bf02627a5e9d19f2f89957a8be9e67b92d5de6b3e95951` |
| meta.json | 372 | `fb45753ab75ab633c19ba3d30d49c1975338954a1ca775e9a76f064125626255` |

Importar e **selecionar o ID novo** no GameNative. Manter as configurações
do último teste (`opaque`, descriptorBuffer desligado, DXVK info).
O logger já está ligado por padrão: `QUASAR_DIAG=0` apenas o desliga.
Ele registra últimos 256 eventos e despeja o histórico na primeira falha
instrumentada, em stderr/logcat; não requer root. Não usar para comparar FPS.

Após a tela parar, com ADB conectado, executar na raiz do repo
`./quasar/scripts/collect-gta-diag.ps1`. Não limpa logs nem fecha o jogo.
O resumo identifica primeira falha por processo, retornos, errno/duração,
handles de sync, IBs e arquivo/linha de device/queue loss.
É observabilidade, não atribuição automática de causa física.

Compilação, replay e seis testes de parser PASS; logger CPU no S926B PASS
(256 eventos ordenados, oito falhas sintéticas, errno preservado, dois canais
idênticos e modo desligado silencioso). ADB voltou e coletor funcionou.
Execução Cuphead com **este** ICD **FAIL**; GTA diagnóstico **NOT TESTED**.
O 0018 puro já falhou também com `opaque`/descriptorBuffer=0.
[Evidência e limites](../../../data/devices/SM-S926B/2026-10-01-gta-diag1-04/RESULTS.md).
