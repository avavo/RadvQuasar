# Quasar 0.4.5 R4 + correção RE Engine (Xclipse 940)

Importe `Quasar-v0.4.5-R4-REEngine.zip` pelo seletor de drivers (AdrenoTools) do
Winlator e selecione-o no contêiner ou no atalho do jogo. **Não precisa trocar o
Wrapper, o Wine nem mexer na pasta do jogo.**

## O que muda em relação ao R4

Renderização, compilador de shaders e padrões de BCn são os mesmos do
`Quasar-v0.4.5-BCN-R4-Experimental`. O build ID também é o mesmo, então os caches de
shader/pipeline já gerados com o R4 continuam valendo.

Acréscimo: correção para jogos RE Engine (RE4 Remake, RE2/RE3, Village...) guardados
no armazenamento compartilhado do Android (`/storage/emulated`). Esses jogos verificam
o tempo todo se existem arquivos soltos em `natives/STM/...`. Sem essa pasta, o Wine
varria a pasta do jogo inteira pelo FUSE do Android a cada verificação. As threads do
jogo ficavam presas nisso, e o RE4 travava em ~7 FPS em qualquer cena, até na tela de
carregamento.

Uma vez por processo, se a pasta do executável tem `re_chunk_000.pak` e está em FUSE,
o driver cria a pasta vazia `natives/STM` e o arquivo vazio `natives/STM/.ciopfs`. Esse
marcador faz o Wine pular a varredura, e é correto porque o armazenamento do Android já
não diferencia maiúsculas de minúsculas. Nada mais é criado ou alterado na pasta do jogo.

Desligar: `QUASAR_REENGINE_FUSE_FIX=0` nas variáveis do contêiner/atalho, ou
`adb shell setprop debug.quasar_reengine_fuse_fix 0`.

## Medido no SM-S926B (RE4 Remake, VKD3D 3.0.1)

Com o marcador (criado à mão, mesma cena, sem reiniciar): 6,4 → 14,5 FPS; gameplay ~20 FPS.
Com ESTE build: o driver carregou e criou `natives/STM/.ciopfs` sozinho 24 s após abrir.
**Teste incompleto:** a sessão do Winlator fechou ~25 s depois (o mesmo já tinha ocorrido
com o R4 na tentativa 28). Causa não identificada; título/FPS com este build não medidos.

## Limites que não dependem do driver

- **VKD3D 2.8**: o Wrapper padrão do Winlator zera as capacidades de subgrupo de
  qualquer GPU. A VKD3D 2.8 então desliga as WaveOps e o RE4 mostra "GPU not supported".
  Pelo driver não dá para corrigir; use a **VKD3D 3.0.1**, que abre com o Wrapper padrão.
- **Samsung GOS (Game Booster)**: enquanto o Winlator é tratado como jogo, o GOS trava a
  GPU em 252–450 MHz (máx. 1095) e a CPU em ~0,9–1,5 GHz. Tirar o Winlator da gestão de
  jogos subiu os tetos no mesmo aparelho.
- **Temperatura**: com o aparelho quente, o controle térmico da Samsung limita a GPU
  (ex.: 400–450 MHz com a GPU a 67 °C).

## Fonte

`vk_xclipse_reengine.c/.h` e `source-profile.json` acompanham o pacote. Base: perfil
`vendored-mesa-bcn-r4-20261017` + `vendored-mesa-r4-reengine-20261018` (2 arquivos
alterados, 2 novos). Relatório: `docs/investigations/re4-startup-performance-20261018.md`.
