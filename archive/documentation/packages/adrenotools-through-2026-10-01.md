# Pacotes adrenotools Quasar (2026-10-01)

> Documento histórico preservado na reorganização de 2026-10-03.
> Para o estado vigente, consultar [estado atual](../../../docs/current-status.md).

Atual: [v0.1.9-0019](../../../packages/quasar940-adrenotools/0019/README.md) (produção) e
[v0.1.9-diag2](../../../packages/quasar940-adrenotools/0019-diag2/README.md) (mesmo fix + recorder).
**ZIP diag2 completo enviado ao Download do S926B**, hash conferido, ID
Quasar-v0.1.9-diag2. Importar/selecionar manualmente, manter opções Ludashi.
0019 pool/BCn nativo PROVEN, 220/220 versus 0018; gameplay/visual ainda
NOT TESTED. Cuphead diag1 FAIL com syncobj timeout; leak/causa OPEN.
[Evidência atual](../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).
As entradas seguintes são histórico dos pacotes anteriores.

**Ludashi testado depois:** Cuphead DX11/x64 e GTA DX9/x86 com 0018 têm
corrupção/device loss; stock sem loss nas janelas e sem artefatos pelo relato.
Diag1 ainda não usado; mesmo ZIP, só coletor/diagnóstico documental ampliado.
[Teste, imagens e baseline por app](../../../data/devices/SM-S926B/2026-10-01-winlator-games-05/RESULTS.md).

Atual: [v0.1.8-0018](../../../packages/quasar940-adrenotools/0018/README.md), ZIP separado em Downloads, corrigindo
import FD na janela GPU 32-bit, PROVEN nativamente no S926B. Não substitui
o 0.1.7/r2. **GTA SA continua FAIL** no 0018 com descriptor buffers ativos
e desligados; opaque/off posterior também falhou.
[Fix, regressão e jogo](../../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md).

Diagnóstico separado: [v0.1.8-diag1](../../../packages/quasar940-adrenotools/0018-diag1/README.md), logger ligado por
padrão, ring 256 + primeira falha/errno/duração/sync/IBs/device loss.
ZIP em Downloads; não substitui produção, não é correção de gameplay.
Compilação/ZIP/replay/parser e logger CPU/coletor no S926B PASS;
execução ICD/GTA diagnóstico NOT TESTED.
Manter opaque/off, selecionar ID novo e coletar sem fechar jogo.
[Evidência vigente](../../../data/devices/SM-S926B/2026-10-01-gta-diag1-04/RESULTS.md).

## Histórico: Quasar v0.1.7 — pacote adrenotools r2

Metadados versionados em [`meta.json`](../../../packages/quasar940-adrenotools/meta.json). O ZIP e o ICD são outputs
locais ignorados, não novos binários commitados nesta pasta.

O pacote em `C:/Users/usuario/Downloads/AMD_RADV_Quasar_v0.1.7.zip` foi
atualizado a pedido do usuário, sem recompilar nem alterar o driver:

- Nome interno: **Quasar-v0.1.7-0017-r2**; `packageVersion` = `"2"`.
- Marca v0.1.7 preservada; autores Avavo, Soula; Mesa `26.3.0-devel`.
- API mínima 34; `libraryName` = `vulkan.quasar.so`.
- ZIP: somente `meta.json` e `vulkan.quasar.so` na raiz.
- Nome único para distinguir esta importação do ID genérico/built-in `Quasar`.

| Artefato | Tamanho | SHA-256 |
| --- | --- | --- |
| ZIP r2 atual | 4.386.907 bytes | `9fb9405a3a00e05820987cf1634be95ffde95cec749b244d8ef1e29c7e6e2dac` |
| SO 0017, inalterado | 18.261.336 bytes | `2bd05c94345446378f144d68e8823413e77ccb402704b58c1e43e8279cd687be` |
| ZIP anterior, backup | 4.078.159 bytes | `66b8b88dc5108f2cd0e031c5b7f62ed70a1757c2d082a03e9ad116637f69de73` |

Backup recuperável: `C:/Users/usuario/Downloads/AMD_RADV_Quasar_v0.1.7-before-r2-20261001.zip`.
Output intermediário: `quasar/build-zip-v017-r2-20261001/`.
O ZIP novo foi reaberto: JSON validado, layout de dois arquivos conferido,
SO descompactado com hash idêntico ao 0017 validado e hash do ZIP em Downloads
igual ao output. O original foi copiado para backup antes da substituição.

Para reempacotar, combinar estes metadados com o SO stripped de hash acima,
mantendo os dois arquivos na raiz. Timestamp/compressor podem alterar o
hash/tamanho do ZIP; a identidade do driver é o hash do SO.

Importar o ZIP e selecionar **Quasar-v0.1.7-0017-r2** no app. A seleção antiga
`Quasar` não comprova o carregamento deste pacote. Nenhum app foi instalado
ou reconfigurado nesta atualização; o arquivo no PC não atualiza sozinho o
driver selecionado no telefone.

Esta é uma revisão de **empacotamento**, não um novo fix de Wine ou medição
de FPS. A primeira tentativa de GTA SA parou por `wine` não encontrado;
na posterior, Proton inicia e 0017 mostra imagem 3D, mas congela (TESTED / FAIL).
DXVK info identifica o Quasar/r2 e registra device loss em dois lançamentos;
Samsung capturado mantém frames após reset na janela. Causa OPEN;
descriptor buffers off ainda NOT TESTED. O ZIP/SO não mudou nesta investigação.
[Diagnóstico GTA SA](../../../data/devices/SM-S926B/2026-10-01-gta-sa-dxvk-info-02/RESULTS.md).
O resultado x86 55–60 fps foi medido com p71e no S721B, sendo
atribuído ao fix portado no 0017.
[Evidência do driver](../../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md) ·
[revisão e escopo](../../../quasar/docs/p71e-source-review-20261001.md).
