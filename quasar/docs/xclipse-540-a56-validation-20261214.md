# Validação do Xclipse 540 no Galaxy A56

Data: 2026-12-14
Dispositivo: Samsung Galaxy A56 `SM-A566E`, Exynos 1580 (`s5e8855`)
GPU reportada: `Quasar Xclipse 540 ARIEL Mesa 27.0.0-devel`

## Resultado final

O ICD Quasar compilado para esta validação renderizou o triângulo vermelho em
duas execuções consecutivas no A56, com cache de shaders habilitado. Em ambas,
o harness Vulkan criou o dispositivo, a imagem RGBA8 linear de 64×64, o pipeline
gráfico e o submit. O readback encontrou 1.152 pixels vermelhos e 2.944 pretos,
sem pixels de outra cor, pixels incorretos ou violações de guarda; a GPU concluiu
o trabalho (`gpu_completed=1`).

SHA-256 do ICD final: `f59b9b13d4c61419f5f8e176473192e7f75106dd569e0f20fcfeed895eae291e`.
Ele foi carregado de `/data/local/tmp` via ADB/root; o driver do sistema não foi
substituído.

## Correções aplicadas

O A56 usa core de shader GFX11 com processador de comandos GFX10.3. A etapa NIR
do Quasar tratava exports de cor como GFX10.3, usando máscaras de canais
pareadas e a flag `COMPR`. O código do Jim usa a convenção GFX11: máscara por
VGPR e sem `COMPR`. O Quasar agora aplica essa convenção para exports de cor e
MRTZ quando `gfx11_export_conventions` está ativo. A UUID de cache dos cores
híbridos inclui uma nova versão de ABI.

Uma matriz de fragment shaders encontrou que pixels descartados ainda
escreviam depth no caminho `kill`. A causa foi o bit VM do último PS export,
usado pelo workaround Xclipse existente no ACO para a Xclipse 940, mas não
ativado para a 540. O Quasar agora ativa esse caminho também na Xclipse 540
quando a ISA GFX11 e `RADV_XCLIPSE_EXP_VM` estão ativos. A UUID de cache inclui
a ABI e a opção correspondentes. A tabela de contexto Xclipse 540 portada do
JimVulkan também está integrada.

O probe adicional isolou uma diferença no layout das imagens `HOST_TRANSFER`:
o RADV já escolhia backing linear alinhado para imagens óptimas comuns na
Xclipse 940, mas deixava a Xclipse 540 usar backing tiled. A política agora
inclui a 540 para imagens óptimas, de formato plain, uma plane e sem memória
externa. Com essa alteração, a GPU passou a ler corretamente os pixels escritos
pelo host.

## Critérios adicionais

- **Exports de fragment shader, discard/demote, depth e MRT:** 8 configurações
  × 72 casos = **576/576 PASS**. A matriz cobre `kill` e `demote`, um e dois
  color targets e depth implícito e explícito.
- **Formatos e criação de imagens:** **PASS**, 18 formatos auditados, 252
  consultas de propriedades, 105 imagens criadas e zero erros.
- **Compute, transfer e depth/stencil sem host image copy:** **25/25 PASS** no
  Quasar, incluindo armazenamento/amostragem RGBA16F e clear, render,
  amostragem e comparação D32S8.
- **Host image copy:** depois da correção, a probe completa passou **37/37**,
  incluindo os seis casos host→GPU que falhavam antes: formatos Vulkan 37
  (RGBA8), 64 (A2B10G10R10) e 97 (RGBA16F), nos mips 0 e 1. A variante com
  barreira explícita também passou **37/37**. O suporte foi validado nesses
  caminhos e formatos; isso não representa aprovação Vulkan completa.
- **Layouts e uso de imagens:** sete modos passaram **89 verificações**,
  cobrindo imagens lineares e óptimas RGBA/BGRA, render target linear,
  render→sample e imagens linear/óptimas compartilhando uma alocação. Zero
  pixels incorretos ou violações de guarda.
- **Alocação, transfer e sample em várias resoluções:** **40 verificações** em
  quatro resoluções (64×64 até 1920×1080), com duas rodadas, 16 MiB residentes,
  sampling nearest, gradiente e gradiente com offset. Todas passaram sem pixels
  incorretos ou violações de guarda.

## Testes BCn no Galaxy A56

O mesmo ICD final, com hash `f59b9b13d4c61419f5f8e176473192e7f75106dd569e0f20fcfeed895eae291e`,
passou **64/64 casos de textura BCn** no perfil de decode exato. A matriz cobre
BC1, BC2, BC3, BC4, BC5, BC6H unsigned/signed e BC7, incluindo variantes sRGB,
BC4/5 signed, mipmaps, imagens padded e desalinhadas, arrays, volumes, image
copy, block copy, swizzle, imagens 1×1 e filtragem linear. Cada consulta legacy,
Properties2 e Properties3 concordou; não houve violações de guarda.

Os decoders BC6H e BC7 também passaram no probe compute com **1.024 blocos por
codec**. O teste de estado passou para BC4, BC6H e BC7, com 420 dispatches por
formato, dois descriptor sets, offsets dinâmicos, push constants parciais e
reset de command buffer/pool. BC4 passou ainda nos uploads legacy, Vulkan core
1.3 e KHR; BC7 passou nessas três APIs também.

Quatro casos sRGB BC1–BC3 chegaram a 4 níveis de diferença no canal linear por
arredondamento diferente da paleta RGB565 antes da curva sRGB. BC4 e BC7 com
filtro linear chegaram a 2 níveis por precisão de interpolação do sampler. O
probe agora aplica esses limites específicos; os casos repetidos passaram sem
pixels fora da tolerância ou violações de guarda. Essa calibração está em
[vk-bcn-pattern-probe.c](../tools/vk-bcn-pattern-probe.c).

**Configuração do teste:** a Xclipse 540 não anuncia `textureCompressionBC` no
ambiente padrão (`0`). Os processos de teste ativaram `RADV_XCLIPSE_BC_EMULATION=1`
somente em seus ambientes. A matriz exata também usou `QUASAR_BCN_COMPRESSED=0`.
Nenhuma propriedade persistente foi alterada no Android.

O perfil comprimido de RAM padrão foi medido separadamente: BC4 apresentou até
2 níveis de diferença no carrier EAC, e o alias BC7→BC3 gerou 14.971 pixels fora
do oráculo na imagem 128×128. BC7 passou sem diferenças com `QUASAR_BC7_BC3=0`
no modo 2. Use essa opção ou o modo exato quando o conteúdo exigir semântica
BC7 sem perda.

As amostras térmicas durante os testes registraram AP até 49,7 °C, bateria até
36,1 °C e skin até 42,0 °C; a última leitura da TMU da GPU foi 57 °C. As leituras
foram registradas ao longo da matriz, sem corte térmico no runner.

## Evidências

- [Triângulo final, primeira execução](../../dist/a56-xclipse540-validation/device-run-21-final-host-layout-fix-triangle.txt)
- [Triângulo final, repetição com cache](../../dist/a56-xclipse540-validation/device-run-22-final-host-layout-fix-triangle-repeat.txt)
- [Matriz de exports (resumo)](../../dist/a56-xclipse540-validation/material-matrix/matrix.json)
- [Auditoria de formatos no build final](../../dist/a56-xclipse540-validation/format-audit-final-host-layout-fix.txt)
- [Probe completa de operações no Quasar](../../dist/a56-xclipse540-validation/ops-probe-final-host-layout-fix.txt)
- [Probe com barreira explícita host→GPU](../../dist/a56-xclipse540-validation/ops-probe-host-barrier-final-host-layout-fix.txt)
- [Snapshot térmico após os testes finais](../../dist/a56-xclipse540-validation/temperature-after-host-layout-fix.txt): G3D 50 °C e bateria 33,9 °C.
- [Sete modos do probe de layout](../../dist/a56-xclipse540-validation/image-layout-optimal_rgba.txt): demais logs `image-layout-*.txt` no diretório de validação.
- [Probe de memória, duas rodadas](../../dist/a56-xclipse540-validation/image-memory-rounds2-resident0.txt)
- [Probe de memória com 16 MiB residentes](../../dist/a56-xclipse540-validation/image-memory-resident16m.txt)
- [Sampling com gradiente](../../dist/a56-xclipse540-validation/image-memory-gradient.txt) e [gradiente com offset](../../dist/a56-xclipse540-validation/image-memory-gradient-offset.txt)
- [Snapshot térmico após as verificações extras](../../dist/a56-xclipse540-validation/temperature-after-more-checks.txt): G3D 47 °C e bateria 35,0 °C.
- [Matriz BCn exata final](../../dist/a56-xclipse540-validation/more-probes/final-exact-results.json): 64/64 casos aprovados.
- [Relatório BC core compute](../../dist/a56-xclipse540-validation/more-probes/bc-core.log): BC6H unsigned/signed e BC7, 1.024 blocos por codec.
- [Manifesto de build do probe BC core](../../dist/a56-xclipse540-validation/more-probes/bc-core/build-manifest.json).
- [Estados e APIs de upload BCn](../../dist/a56-xclipse540-validation/more-probes/extra-results.json).
- [Consulta BC7 no perfil padrão](../../dist/a56-xclipse540-validation/more-probes/default-feature-probe.log): `textureCompressionBC=0`; o probe informa `SKIP` até a emulação ser habilitada no processo.
- [Diagnóstico do perfil comprimido padrão](../../dist/a56-xclipse540-validation/more-probes/seed-results.json) e [BC7 com alias desligado](../../dist/a56-xclipse540-validation/more-probes/profile2-bc7-aliasoff-tight.log).
- [Amostras térmicas BCn](../../dist/a56-xclipse540-validation/more-probes/temperature-after-bcn-tests.txt) e [TMU da GPU](../../dist/a56-xclipse540-validation/more-probes/gpu-tmu-final.txt).
- [Resultado estruturado e hashes](../../dist/a56-xclipse540-validation/validation-result.json)
- [Perfil temporário de identidade da fonte final](../../dist/a56-xclipse540-validation/source.validation-final.json); verificação de 12.076 entradas passou.

O teste valida os caminhos funcionais descritos acima nesse A56. Não mede
desempenho e não representa aprovação de CTS Vulkan nem validação de jogos.
