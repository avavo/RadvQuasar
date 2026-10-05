# BC4–BC7 no geom7: nenhum caminho correto, SM-S926B, 2026-10-05

**Snapshot anterior ao fix:** os defeitos abaixo foram reproduzidos e corrigidos
no 0030; [resultado posterior](../2026-10-05-bcn-0030-28/RESULTS.md).
Os registros originais foram preservados. A correção de sonda não equivale
a validar todos os artefatos ou o FPS do RDR2.

Motivo: no RDR2 com o geom7 (sem travar), pelo, vegetação, neblina e céu aparecem com o recorte
de alfa falhando (árvores ao fundo como retângulos escuros, barba em tiras opacas). Prints do usuário;
print do benchmark a 9,3 FPS naquele instante (não relatório de média final).

## Quem decodifica BCn no jogo

`radv_physical_device.c`: no 940 a emulação BC4–BC7 do Quasar (`radv_meta_bc_decode.c` +
`bc_decoder.glsl`) fica **desligada por padrão** e `textureCompressionBC` não é anunciado. Com isso o
DXVK/jogo usa a emulação BCn do **Wrapper do launcher** (`libvulkan_wrapper.so`, carregado no RDR2;
`libbcn_layer.so` não aparece nos maps). A emulação BC4–BC7 do launcher já constava como defeituosa.
`RADV_XCLIPSE_BC_EMULATION=1` / `debug.radv_xclipse_bc_emulation=1` liga a do Quasar.

## Sonda `vk-bcn-pattern-probe` direto no ICD (sem Wrapper), geom7 `c7aedf1f…`

Runner `quasar/scripts/run-bcn-emulated-device.sh`; variantes tight 128×128, mip (nível 3 de 4),
tiny 1×1; gabarito CPU (inclui o decodificador BPTC do Mesa). Contadores GPU parados.

- Emulação desligada ([raw/geom7](raw/geom7)): todos os formatos `SKIP unsupported` (BC não anunciado).
- Emulação ligada ([raw/geom7-emul](raw/geom7-emul)):

| Formato | Caminho no Quasar | Resultado |
| --- | --- | --- |
| BC1, BC3 | nativo (texture unit) | diferenças ≤ 2 níveis, iguais ao controle Samsung de 2026-10-04 |
| BC4 UNORM | transcode para BC3 (R ← A) | **tudo zero** |
| BC5 UNORM | re-encode para EAC_R11G11 | **tudo zero** |
| BC7 UNORM | decode + re-encode para BC3 | **tudo zero** |
| BC4/BC5 SNORM | decode para R8/RG8 SNORM | lixo (ex.: 0xb3 por 0x06) |
| BC7 sRGB | decode para RGBA8 | lixo |
| BC6H U/S | decode para RGBA16F | lixo |

Repetido com `MESA_SHADER_CACHE_DISABLE=true`: igual. **Nenhum formato emulado correto.** O código do
shader (seleção de formato, encoder BC3, swizzles) foi revisado sem erro aparente; os dois sintomas
(zero nos carriers comprimidos, lixo determinístico nos planos descomprimidos) apontam para a leitura
do plano 0 pela view uint ou para a escrita/leitura do plano 1 no 940. **OPEN.**

## Próximo

Depurar a emulação do Quasar com esta sonda como gabarito (como no 0025): isolar leitura do plano 0,
escrita do plano 1 e a view de amostragem, corrigir e validar todos os formatos; só então ligar por
padrão. A camada do launcher não é alterada. Também medir quanto a emulação ocupa de memória no RDR2
(BC6H vira RGBA16F, 8×).
