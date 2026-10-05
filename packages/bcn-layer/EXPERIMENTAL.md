# 0002 — hardening experimental da camada BCn

**Não instalado, não incluído no ZIP geom2, não recomendado para jogos.**
O pedido principal é BC1–BC3; o caminho de produção continua nativo com 0024.
Este candidato preserva o trabalho extra da revisão ampla, sem promovê-lo.
[Revisão prioritária e limites](../../data/devices/SM-S926B/2026-10-04-bcn-native-review-17/RESULTS.md).
O [controle posterior 120/120 com camada original](../../data/devices/SM-S926B/2026-10-04-bcn-native-closure-18/RESULTS.md)
concluiu a revisão nativa, **sem executar/promover este candidato**.

## Base e implementação

`leegao/bcn_layer` `20a34110a47db879aba7a5aa6d08604259f8287a`,
mais 0001, depois [0002-bcn-hardening.patch](0002-bcn-hardening.patch).
Não modifica Mesa ou a lista padrão de patches do Quasar.

| Defeito auditado na camada antiga | Alteração do candidato |
| --- | --- |
| Uploads core/KHR e lookup divergentes | Hooks partilhados GIPA/GDPA, aliases Copy2/BindMemory2; nomes inexistentes no downstream não anunciados por GDPA |
| Compute injetado altera pipeline, descriptors e push constants | Histórico ordenado de estado compute, replay após decode; novos entrypoints core/KHR/EXT tratados |
| Descriptors apontam para variáveis fora de escopo | Buffer infos com lifetime válido durante UpdateDescriptorSets |
| Staging ignora memory requirements | Usa size/alignment/type bits do driver; seleção compatível e limpeza em falha |
| Buffers temporários/pools dependem de fence nulo durante recording | Recursos pertencem ao command buffer até reset/free; pools de descriptors recicláveis |
| Offset do upload não respeita alinhamento SSBO | Base alinhada, resto transmitido ao shader e limites/range verificados |
| Queries antigas/moderna anunciam coisas diferentes | Properties/Properties2/Properties3 e image properties coerentes para formatos emulados |
| sRGB convertido antes de quantizar RGBA8 UNORM | Texels mantidos codificados, imagem substituta SRGB; evita dupla conversão |
| SNORM flag sem implementação no shader | Endpoints assinados e saída SNORM implementados |

Modo de decode: buffer compute → cópia para imagem substituta; o modo
image-view antigo fica desativado. Submit/fence são encaminhados ao driver,
sem a antiga interceptação incompleta de QueueSubmit2/KHR.

BC1–BC3 em auto continuam passthrough nativo, preservando 0001/0024.
**Não usar a tabela como PASS global dessas mudanças.**

## Evidência obtida / não obtida

- Build 07: matriz Quasar 14 formatos × 4 variantes × 3 APIs coletada no
  S926B; 96 casos de formatos emulados passaram o gabarito CPU. Controle
  Samsung também terminou, mas a captura local é parcial e ainda não permite
  comparar todos os 168 pares offline. 72 pares nativos comparados exatamente.
- Build 04: a sonda registrou 1260 resultados de estado compute corretos,
  com dois sets, offsets dinâmicos e pushes parciais. Na revisão offline,
  o fixture recebeu barreiras entre writes repetidos, limpeza/mudança de
  valor entre resets, wait finito e destruição explícita dos objetos.
  **Fixture revisado NOT TESTED na GPU**: a coleta anterior não basta para
  certificar os resets e o contrato de sincronização da implementação atual.
- Staging: sete testes de falha/requisitos compilados com warnings como
  erros; execução Android CPU anterior PASS, **gpu_tested=0**.
- Patch final inclui mudanças posteriores de mutable/image format list e
  hooks adicionais: replay/build offline, **essa revisão final não tem
  revalidação GPU completa**. Não transferir o PASS da build 07.
- Jogos, descriptor buffer, shader objects, push descriptors, arrays/3D,
  secondary CB, submits concorrentes e desempenho: **NOT PROVEN/NOT TESTED**.
- A regressão 220/220 não foi repetida com esta camada.

## Limites deliberados e riscos OPEN

Fail-closed em emulação: transfer-only queue, storage/attachments,
transfer-src/readback BC, sparse, linear, block-texel views, cadeias pNext
não tratadas e estado de push descriptors não restaurável. Rejeitar esses
usos evita corrupção silenciosa, **mas pode quebrar aplicações** que hoje
esperam tais capabilities. Native BC1–BC3 não recebe essas restrições.

O replay guarda o histórico inteiro de binds/push constants: crescimento de
memória e custo potencial O(N²) com muitos uploads. Auditoria concorrente e
performance ainda pendentes. Não substituir a camada de um launcher com isto.

## Replay opt-in (sem instalar)

```powershell
./quasar/scripts/prepare-bcn-layer.ps1 -SourceRepository <clone-bcn-layer> -Output <nova-arvore> -ExperimentalHardening
```

Sem `-ExperimentalHardening`, o preparador aplica apenas 0001.
Compilar com `build-bcn-layer.sh`; saídas existentes não são sobrescritas.
O helper `run-bcn-graphics-regression.sh` apenas coleta uma futura comparação
baseline/candidato; **não foi executado nesta rodada**, nem autoriza promoção.
