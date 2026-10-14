# Quasar 4 Paridade — Xclipse 940

Perfil de 14/10/2026 baseado no Quasar Integrada/Compat 9. O binário final
exporta os 16 formatos BC1–BC7, anuncia a união das extensões ausentes em
relação aos dois relatórios fornecidos e usa a memória protegida Samsung.
A classificação Vulkan é integrada, com uma família `flags=31`, quatro filas.

O [manifest](profile.json) fixa 23 patches e 154 fontes alterados, incluindo
as correções finais. Os perfis intermediários são registros da investigação;
aplicar a série inteira, até `0021`. A alocação protegida genérica dos primeiros
patches e a tentativa de filtragem min/max foram substituídas antes da entrega.

## Extensões acrescentadas

| Extensão | Implementação validada |
| --- | --- |
| `VK_EXT_cooperative_matrix_maintenance1` | Consulta Properties2; tamanhos 16×16×16 e subgrupos 32/64 |
| `VK_KHR_cooperative_matrix` | FP16 × FP16 + FP32 → FP32 por operações ALU do subgrupo |
| `VK_EXT_pipeline_protected_access` | Pipeline compute protegido e submissão concluída |
| `VK_KHR_unified_image_layouts` | GENERAL/ótimos em cor, profundidade D16/D32 e MSAA4 com resolve |
| `VK_AMD_gpa_interface` | Sessões de timestamps GPU, cópia, reset e reutilização de comandos |
| `VK_EXT_image_compression_control_swapchain` | Swapchain Android com compressão desabilitada |
| `VK_EXT_present_timing` | Consulta de propriedades/domínios, fila de resultados e IDs de oito apresentações |
| `VK_KHR_present_id` | IDs de apresentação pela camada Android |
| `VK_KHR_present_id2` | IDs de apresentação pela camada Android |
| `VK_KHR_present_wait` | Ponte para o dispatcher de espera do mesmo loader Android |
| `VK_KHR_present_wait2` | Espera de oito apresentações Android |
| `VK_KHR_swapchain_maintenance1` | Liberação de imagem adquirida e apresentação seguinte |
| `VK_EXT_present_mode_fifo_latest_ready` | Seleção do modo e apresentação Android |

Também é anunciado o alias implementado `VK_EXT_swapchain_maintenance1`.
O nome correto da primeira extensão inclui o sufixo `maintenance1`.
Consulta, features opcionais e comandos seguem o que cada implementação aceita;
anunciar uma extensão não implica habilitar todas as suas features opcionais.

## Memória protegida e os 64 MiB

O stock Samsung revelou um heap de 64 MiB com tipos `flags=33`
(`DEVICE_LOCAL | PROTECTED`). Sua alocação abre
`/dev/dma_heap/system-secure-gpu_buffer-secure`, aloca DMA-BUF e importa no SGPU.
O Quasar usa esse mesmo caminho para recursos e buffers internos protegidos.
Não tenta a alocação GEM criptografada genérica se o heap Samsung falhar.

`protectedMemory=1`, `pipelineProtectedAccess=1` e o bit protegido das filas
dependem da disponibilidade desse heap. Ele fica habilitado por padrão;
`RADV_XCLIPSE_SECURE_HEAP=0` permite desabilitá-lo. A execução foi testada
nas quatro filas e com um pipeline compute de acesso exclusivamente protegido.
Os resultados protegidos não foram mapeados nem copiados para memória comum.
A sonda do heap confirma que o kernel recusa `mmap` pela CPU.

**Os 64 MiB têm função real para recursos protegidos.** Não representam RAM
adicional nem demonstram ganho em jogos. O antigo heap adicional do Quasar,
com tipos comuns `flags=7/1`, era uma classificação diferente: ele foi substituído
pelo heap seguro com tipos protegidos. Uso local de 8 MiB e orçamento anunciado
de 64 MiB foram conferidos; pressão global de outros processos nesse heap não
é exposta pela consulta SGPU disponível.

## Formatos BCn e a contraprova BC4

São exportados os 16 formatos Vulkan de IDs 131–146: BC1 RGB/RGBA, BC2, BC3
e BC7 UNORM/sRGB; BC4/BC5 UNORM/SNORM; BC6H UFLOAT/SFLOAT.
`textureCompressionBC=1`.

BC1–BC3 mantêm a amostragem nativa. BC4–BC7 usam decodificação por computação
na GPU e uma representação interna sem compressão. O caminho ASTC de
transcodificação continua opt-in; não é o padrão deste pacote.
Há custo de memória e trabalho na GPU; a entrega não afirma melhora de FPS.
BC4–BC7 não anunciam redução de filtragem min/max: os ensaios não validaram
esse comportamento, e apenas copiar esse bit do RADV seria incorreto.

O resultado externo `BC4=PASS`, com bloco `80 80 00 00 00 00 00 00`, foi
**invalidado como prova de decodificação nativa** pela contraprova relatada
pelo usuário. Endpoints iguais e seletor zero produzem uma constante e não
exercitam a interpolação. Não recebemos o código e log originais para reprodução.
O suporte nativo no silício permanece inconclusivo; falhas de descritor também
não provam ausência do codec. Esta entrega não ativa um descritor BC4 experimental.

Os testes Vulkan do decodificador Quasar usam endpoints diferentes (`237/17`
e `17/237`), seletores variados e comparação com a referência CPU. Não são
apresentados como teste direto do silício. As oito variantes BC1–BC3 foram
comparadas byte a byte com o stock Samsung. A regressão extra inclui valores
assinados, HDR positivo/negativo, filtragem BC4, mips, cópias e mudanças de estado.

## Limites das demais funções

Matrizes cooperativas suportam a combinação FP16/FP32 16×16×16 declarada,
usando ALU do subgrupo; não há alegação de aceleração WMMA nativa.
Reduções, conversões e operações por elemento opcionais do maintenance1
permanecem desabilitadas. Os 256 resultados de cada matriz foram comparados
com a CPU em subgrupos 32 e 64.

GPA fornece amostras de tempo; contadores de performance, SPM, SQTT e controle
de clocks permanecem desabilitados. As consultas de status são não bloqueantes.

Ao habilitar `unifiedImageLayouts`, imagens comuns usam representação sem
DCC/FMASK/HTILE para permitir os layouts declarados. Isso pode reduzir uma
otimização de compressão. Modificadores DRM explícitos conservam sua
representação. A feature opcional de layouts de vídeo permanece falsa.

Os testes de apresentação usam um AImageReader como consumidor BufferQueue
real e conferem os pixels de oito frames por modo. Não medem scanout físico.
Os resultados de present timing retornaram IDs válidos e timestamps de estágio
indisponíveis (`0`), comportamento permitido pela
[estrutura Vulkan](https://docs.vulkan.org/refpages/latest/refpages/source/VkPastPresentationTimingEXT.html).
Não se atribuem esses zeros a medições de latência.

## Reprodução e evidências

Base Mesa: `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35` (26.3.0-devel).
Build Android arm64 API 34, NDK r29, glslang 16.6.0, LLVM desabilitado.
ABI de cache: `quasar-parity-abi-samsung-secure-unified-v4`, separada do perfil anterior.

```powershell
python quasar/scripts/prepare-quasar4-parity.py C:/work/mesa-src C:/work/replay.json
./quasar/scripts/build-quasar4-parity.ps1 `
  -SourceDirectory C:/work/mesa-src -OutputDirectory C:/work/parity-build `
  -GlslangDirectory C:/tools/glslang-16.6.0/bin -PythonPackages C:/tools/python-packages
python quasar/scripts/build-parity-probes.py `
  --mesa C:/work/mesa-src --ndk C:/tools/android-ndk-r29 `
  --glslang C:/tools/glslang-16.6.0/bin/glslangValidator.exe --output C:/work/parity-probes
```

Usar checkout limpo para aplicar os patches. Se já estiver preparado,
`prepare-quasar4-parity.py --verify-only` confere a série completa.
O builder também aceita `-ApplyProfile` para executar aplicação e build em sequência.
Um novo binário requer validação própria; os resultados aqui correspondem ao
hash específico registrado na [validação final](../../../data/devices/SM-S926B/2026-10-14-parity-final/public/validation.json).
[Pacote entregue](../../../packages/quasar940-adrenotools/quasar4-parity-20261014/README.md).

O ensaio inicial de execução protegida por GEM genérico reiniciou o aparelho.
O ensaio experimental de descritor BC4 também incrementou contadores de erro.
Essas tentativas estão preservadas em `2026-10-14-parity` e
`2026-10-14-parity-safe`; não são tratadas como validação da entrega.
A bateria final usa o heap seguro Samsung e o decodificador BC por computação,
com contadores anteriores/depois e hash do binário em cada registro.
