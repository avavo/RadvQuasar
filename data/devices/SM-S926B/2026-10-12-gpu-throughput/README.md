# Quasar 4 Throughput: sondas de GPU no SM-S926B

Em 12/10/2026, com Ghost fechado por instrução do usuário, foi comparado o
binário compatível Quasar4+RGB8/P010 com duas políticas runtime existentes.
A política candidata passou a ser o default de um novo pacote separado.
Não houve alterações no Wrapper, clocks, limites térmicos ou gráficos do jogo.

Binário pai testado: `67520667f6187c0ca59e31acd04390d2d0e005cb8fca811235e0274cf79c5d3e`.
Binário final: `49787f1dafe2a02b1487bc5a0d6bc073c06905e32ad147fff8fe0a5beca0458d`.
Perfil e patches: `quasar/radv-integration/magellan-quasar4-throughput`.

## O que mudou

No Xclipse 940, o default HANG_WA passa de 1 (drenar após cada draw/dispatch)
para 2 (drenar antes dos timestamp flushes de CB/DB). CBFLUSH passa de all
para meta: flushes extras de cor permanecem nas operações internas meta.
Barreiras Vulkan, PWS, dependências de memória e outros workarounds continuam.
Existe override legado `RADV_XCLIPSE_HANG_WA=1 RADV_XCLIPSE_CBFLUSH=all`.
Os defaults são internos ao driver, sem configuração extra no contêiner.

## Medidas sintéticas

`vk-draw-throughput-bench` usa timestamps de GPU em um render pass, alterna
cores a cada draw e lê todos os pixels/guardas. Blend de alpha 0,5 verifica
também a ordem dos draws. Cada caso tem uma repetição de aquecimento seguida
de sete medidas; a tabela mostra a mediana das sete. Exclui criação de pipeline.

Comparação através do loader + Wrapper já instalado no Winlator, cujo SHA256
é `fd7e6efc219b63017dab830ccfb58f36d141faaa45b81bf128c7a2e85d0de7dd`:

| Caso | Pai com all/1 | Final default meta/2 | Redução observada do tempo GPU |
|---|---:|---:|---:|
| 128×128, 512 draws, overwrite | 2,023 ms | 1,058 ms | 47,7% |
| 128×128, 512 draws, alpha blend | 3,568 ms | 2,100 ms | 41,2% |
| 512×512, 64 draws, overwrite | 2,475 ms | 2,134 ms | 13,7% |
| 512×512, 64 draws, alpha blend | 4,498 ms | 4,298 ms | 4,4% |

São workloads artificiais simples e não equivalem a ganho de FPS no Ghost.
DVFS permaneceu sob controle do sistema. Leituras de clock antes/depois não
representam a frequência durante cada draw; não houve clocks fixados ou
normalização por frequência. As repetições diretas all1/meta2/meta2/all1
tiveram a mesma tendência, com variação (incluindo um caso meta1 mais lento).
Os logs integrais preservam essa variação; não foi descartada para escolher
apenas os melhores resultados.

## Validação do binário final

- Draws e blend: quatro casos, 32 readbacks, nenhum pixel/guarda incorreto.
- Cópias/barreiras/color/depth: 120 segundos, 10.497 submits/671.808 iterações,
  nenhum erro de readback ou hang; também uma execução adicional de 8 segundos.
- Dispatch chain e host streaming: 8 segundos cada, sem erros.
- GS streams/render, tessellation render e fragment scratch: PASS.
- Transferências e amostragem, até 1920×1080; BC1 e BC3: PASS.
- RGB8: 46 verificações, zero erros. Operações gerais de formatos: 37, zero erros.
- AHB/P010: 20 verificações, zero erros, dois casos indisponíveis pulados.
  Integração com decoder/câmera real não foi testada.
- Quatro extensões QUASAR: ciclo de sessões/features/frames/telemetria PASS.
- Draw/readback pelo loader/Wrapper do Winlator: quatro casos PASS.

Contadores `/sys/kernel/gpu/gpu_info` ficaram idênticos antes/depois de cada
sonda. Isso limita-se à duração e casos testados; não comprova estabilidade
de todos os jogos nem substitui CTS. `validation.json` associa evidência ao
hash exato do binário. `raw/` contém saídas, exit codes, timestamps e contadores.

## Entrega

ZIP AdrenoTools separado: `Quasar-v0.2.6-quasar4-throughput-AdrenoTools.zip`,
com somente `meta.json` e `vulkan.quasar.so` na raiz. Nome no seletor:
**Quasar 4 Throughput**. A configuração do contêiner 1 é respaldada antes de
mudar apenas `graphicsDriverConfig.version`; a build anterior permanece.
`phone-install.json` no diretório do pacote registra seleção, backup e hashes.

**Ganho de FPS no Ghost permanece sem medição.** Para comparar, usar a mesma
cena, resolução, opções gráficas, estado da geração de frames, temperatura
e cache aquecido. Texturas ausentes e materiais do RE2 não são declarados
corrigidos por esta otimização.
