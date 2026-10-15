# Quasar v0.3.7 — limites de arrays

O patch 0041 resolve cadeias de `mov`/`vec` que preservam exatamente os bits antes de consultar o limite superior do índice de um array no NIR. Antes, a análise podia tratar uma cópia de `gl_LocalInvocationID.x` como um índice sem limite conhecido e manter a declaração inteira em memória compartilhada. A correção permite ao passe existente reduzir o array aos elementos que ele prova serem necessários.

No shader N-body original, o grupo de 256 threads passa de 16.384 para 4.096 bytes de memória compartilhada; o grupo de 128 passa para 2.048. O relatório ACO passa de 4/8/8 para 16/16/16 ondas residentes estimadas nas três configurações examinadas. Isso é informação do compilador, não uma medição direta de ocupação física. Os dados do shader, constantes de especialização, trabalho solicitado e operações numéricas permanecem iguais.

| N-body pesado, 36.864 partículas, grupo 256/shared 1024 | Tempo de GPU por dispatch |
| --- | ---: |
| v0.3.6 | 10,246 ms |
| v0.3.7 | 9,110 ms |
| Redução | 11,1% |

São medianas de três execuções por versão, sete amostras após aquecimento e oito dispatches dependentes por amostra, com barreiras e normalização por dispatch. O usuário confirmou o celular parado. As 42 amostras medidas registraram tanto clock quanto limite em `800000` na interface sysfs Samsung. Nenhum clock foi forçado. Os tempos de GPU excluem preparação CPU/readback e não equivalem ao frame completo do Faux. As tentativas anteriores sob outro uso do aparelho ou em frequências diferentes não fundamentam essa comparação.

O shader original usa um passo externo de 1024 e processa 256 elementos de cada bloco; a referência CPU preserva esse subconjunto. Casos adicionais com shared igual a group verificam a simulação completa entre partículas. Não houve alteração do shader do aplicativo.

O novo probe de arrays verificou 20 casos e 230.400 valores de 32 bits: grupos 32/64/128/256, componentes permutados, índice dependente de UBO, último elemento, arrays privados com índice dinâmico, arrays compartilhados aninhados e `atomicAdd` com barreiras. As guardas externas foram preservadas. Passaram ainda HDR/MRT/blur, oito casos de resolve OIT, 11 casos de limpeza com 23.068.672 pixels conferidos, desenhos completos/com scissor, nove configurações N-body e 16 frames BufferQueue GPU-only. São 17 registros do binário final; contadores de falha estáveis.

O cache passa a `quasar-array-bounds-abi-v6`, UUID `f18ff440dcda06bfcb2146271c9d9713`, diferente de `970162cdf90ecf2b544b73025a4a6f07` da v0.3.6. Isso invalida o reaproveitamento de shaders compilados com a análise anterior. A base Mesa, BCn e demais políticas continuam as da v0.3.6.

[Perfil](profile.json): 41 patches, 157 entradas de fonte e 65 inputs externos. O arquivo NIR original foi conferido contra o [mesmo commit no espelho de fontes Mesa](https://github.com/chaotic-cx/mesa-mirror/blob/e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35/src/compiler/nir/nir_split_vars.c). O arquivo anterior e os hashes são preservados no pacote de fontes para conferir o replay do patch. Não foi feita contribuição ao GitLab Mesa.

Prepare a fonte conforme o perfil e use `build-radv-android.ps1 -SourceProfile profile.json -RadvBuildId 4db399c90940ffef1f5b2f51acdbdf97a210d715`. A fonte preparada completa continua sobre Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, 26.3.0-devel; a migração separada para a árvore `mesa/` e BCn segue pendente. O pacote inclui os fontes próprios dos probes, inclusive `perf-shared-bounds.comp`, compilado com `glslangValidator -V --target-env vulkan1.1`. APK e shaders extraídos do aplicativo permanecem locais.

[Evidências e limites](../../../data/devices/SM-S926B/2026-10-15-array-bounds/README.md). Driver: `889b1e439b69b3ac57f09bfae729c73d135c97f4be19ba935b92a96ac7e15c2d`. Faux v0.3.7, jogos, CTS, scanout físico e ganho de FPS total permanecem sem validação. O agente não operou nem alterou o Faux ou as configurações do celular. A redução isolada não é uma alegação de vitória sobre o Jim no benchmark completo.
