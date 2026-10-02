# Quasar v0.1.9-diag2 — próximo teste Cuphead

ID **Quasar-v0.1.9-diag2**, ARM64/API 34, Avavo/Soula.
Mesa `e1f3f372` + 0001–0019 + addon diag2 separado. [Metadados](meta.json).
Fix 0019 provado nativamente; logger registra a primeira falha, sem alterar
timeouts/features. **Execução GPU/gameplay desta build diag2 NOT TESTED**
no fechamento; não é promessa de correção do artefato ou do hang do jogo.

ZIP completo enviado a **`Download/AMD_RADV_Quasar_v0.1.9-diag2.zip`**
no SM-S926B, SHA conferido igual ao PC. Nenhuma importação/seleção automática.
Importar e selecionar o ID novo no Ludashi; manter Proton/DXVK, auto/BCn=3
e demais opções. Ignorar o `.so` avulso enviado antes da correção do pedido.

| Artefato | Bytes | SHA-256 |
| --- | --- | --- |
| ZIP | 4389710 | `3a432f363e560bf0ab232005029dc983e14c67a26c62a016cdae541d24e5d1a8` |
| SO stripped | 18267096 | `1d1d4da850077feaeac8177b1ee058f9c200ecb852d18ca6d36fa2a41616401e` |

No PC: `C:/Users/usuario/Downloads/AMD_RADV_Quasar_v0.1.9-diag2.zip`.
ZIP reaberto, JSON válido, só meta + SO na raiz, ELF64/AArch64 e dependências
Android; hash do SO descompactado igual ao output. Não sobrescreve 0.1.8/diag1.

Depois de falhar, com ADB novamente:
`./quasar/scripts/collect-gta-diag.ps1 -Package com.ludashi.benchmark -Label cuphead-diag2-20261001-01`.
Logger já ligado; `QUASAR_DIAG=0` desliga. Não usar diag2 para medir FPS.
[Fonte/uso](../../../quasar/radv-integration/mesa-26.3-devel/gta-diag2-20261001/README.md) ·
[evidência e pendências](../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).
