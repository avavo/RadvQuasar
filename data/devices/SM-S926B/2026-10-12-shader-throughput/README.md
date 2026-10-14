# Quasar 4 Throughput 2: candidato de ALU

Após o usuário relatar pequena melhora na versão Throughput 1 e pedir mais,
o Ghost foi fechado por ele. Foram comparadas políticas do mesmo binário
pai, alterando uma opção por processo, antes de mudar qualquer default.

Pai: `49787f1dafe2a02b1487bc5a0d6bc073c06905e32ad147fff8fe0a5beca0458d`.
Final2: `b682e34bb7a306912288039c5d477d42f6f3fcb9b9e0351d96c8bba5273cd721`.
Perfil: `quasar/radv-integration/magellan-quasar4-throughput2`.

## Comparação de shaders

`vk-shader-throughput-bench` renderiza 512×512, mede timestamps e lê todos
os pixels/guardas. Usa 21 classes FP32/i32, cinco medidas após warm-up e uma
referência FADD entre casos. Não habilita Float16/Int64 sem feature; esses
casos foram excluídos. EXP2/DOT4 com overflow artificial também foram excluídos.
O shader de readback faz o resultado alcançar canais RGB visíveis, em vez
de quase sempre zerar o resultado com um fator 1e-30.

As políticas base, delay ALU e PS32 e o binário final2 produziram os mesmos
bytes de imagem em todos os 21 casos. Os hashes foram conferidos com os
arquivos RGBA integrais, não usados como único critério de igualdade.

| Operação | Base, média das duas medianas | Delay ALU, média das duas medianas | Redução observada de tempo |
|---|---:|---:|---:|
| FADD | 1,466 ms | 1,441 ms | 1,7% |
| FMA | 1,466 ms | 1,441 ms | 1,7% |
| Divisão inteira | 3,100 ms | 2,845 ms | 8,2% |
| Recíproco em cadeia | 1,438 ms | 1,445 ms | regressão de 0,5% |

As variações completas estão em `shader-comparison.json`, incluindo casos
com pouco ganho e a pequena regressão. PS32 foi rejeitado: FADD/FMA passaram
de ~1,46 ms a ~2,90 ms. Compute wave32 não foi ensaiado nem aplicado.

São cargas artificiais, sem instruções reais extraídas do Ghost. DVFS ficou
com o sistema, sem clocks fixos ou escrita em sysfs. Essas medidas não são
percentuais de ganho de FPS do jogo.

## Mudança no driver

Ativa por padrão os hints s_delay_alu que o ACO já oferece para esta ISA.
Não altera precisão, wave64 de PS/CS, VOPD, prefetch CP DMA, resolução ou
limites térmicos. A opção explícita `RADV_XCLIPSE_DELAY_ALU=0` retorna à
política de compilação anterior. A identidade do cache inclui a nova
política; pode haver recompilação de shaders na primeira abertura.

## Verificação do binário final

- Replay das sete entradas da série e hashes LF dos 138 arquivos: PASS.
- 21 classes de shader: readbacks byte a byte iguais ao pai, guardas zero.
- Stress de cópias/barreiras/color/depth: 120 segundos, 16.319 submits e
  1.044.416 iterações, sem hang/readback errado.
- Dispatch chain e host streaming: oito segundos cada, PASS.
- Draws/alpha blend, geometria, tessellation, fragment scratch e compute
  scratch com 65.536 threads: PASS.
- Transferências/amostragem de imagens, BC1/BC3, RGB8 e operações de
  formatos: PASS. AHB/P010: testes limitados aos layouts reconhecidos;
  dois casos indisponíveis pulados, sem decoder/câmera real.
- Quatro extensões privadas QUASAR e benchmark através do Wrapper instalado:
  PASS. Nenhuma recompilação ou substituição do Wrapper.

Contadores de falhas GPU ficaram inalterados em cada sonda. Não houve CTS,
teste longo de jogo ou comparação de FPS final2 no Ghost.

## Limite de qualidade BC5/BC7 preservado

Uma sonda adicional de padrões complexos BC5/BC7 com referência CPU e
tolerância de um byte falhou tanto no pai quanto no final2. BC5: 260.458
pixels fora dessa tolerância; BC7: 249.087, em 512×512. Primeiro pixel BC5
real 133,241,0,255 versus referência 142,237,0,255; BC7 real 148,65,65,255
versus 130,66,104,255. A conversão para ASTC já é com perdas.

Os buffers RGBA completos do pai/final2 foram byte a byte idênticos nos
dois casos. Guardas zero, sem mudança de contador GPU. Isso não comprova
qualidade correta; comprova que esta mudança de ALU não alterou aqueles
resultados. Os FAILs foram preservados em `gpu-raw/`, e `validation.json`
tem status `GPU_CORE_PASS_BC_LOSSY_FAILURES_GAME_PENDING`, com ambos os
limites explícitos. Não descartar os FAILs nem divulgar aprovação de BCn
completo. A relação com texturas ausentes no Ghost continua sem isolamento.

## Entrega

ZIP AdrenoTools puro separado, selecionado como **Quasar 4 Throughput 2**
no contêiner 1 com backup; as versões anteriores permanecem disponíveis.
O pacote registra hashes e instalação em `artifact.json`/`phone-install.json`.
Os logs VKD3D/DXVK que o usuário habilitou foram preservados para que a
mudança de logging não se misture à comparação entre drivers.
