# Quasar v0.3.3 — consulta AHB da swapchain Samsung

A v0.3.2 continuou falhando no FauxVkTest. Os logs mostraram o rótulo `Quasar-v0.3.2-swapchain` carregado e `ErrorInvalidDrmFormatModifierPlaneLayoutEXT` no cenário Command Buffer Usage. O teste anterior de import direto não cobria a criação real da swapchain com BufferQueue GPU-only.

Um novo probe reproduziu o erro com a v0.3.2 em 1440×3120 sRGB. A instrumentação identificou a consulta usada pelo loader: `VkAndroidHardwareBufferUsageANDROID`, preenchida por `vk_image_usage_to_ahb_usage`. As duas consultas gralloc antigas modificadas na v0.3.2 não eram chamadas nesse percurso.

A alteração completa essa política no helper de uso AHB, seguindo a [referência do Jim, e4b202e](https://github.com/JimVulkan/radv-xclipse/blob/e4b202ed06e1cf0170d436e01b0ff633036de7d6/src/vulkan/runtime/vk_android.c). Em Samsung, imagens comuns recebem CPU_READ_RARELY/CPU_WRITE_RARELY para obter alocação linear. A adaptação exclui imagens com PROTECTED e uso DEPTH_STENCIL_ATTACHMENT dos novos bits CPU. As consultas antigas continuam conservadoras quando o dispositivo habilita protectedMemory. `MESA_GRALLOC_LINEAR=0` e `debug.mesa_gralloc_linear=0` permitem desabilitar o workaround. Avisos MIT de JimVulkan e Quasar preservados.

## Resultado no SM-S926B

| Caso | Resultado |
| --- | --- |
| v0.3.2, swapchain GPU-only 1440×3120 sRGB | mesma falha `-1000158000` |
| v0.3.3, opções padrão, 1440×3120 sRGB | criação + oito frames PASS |
| v0.3.3, workaround desabilitado, 1440×3120 | mesma falha `-1000158000` |
| v0.3.3, opções padrão, 64×64 sRGB | criação + oito frames PASS |
| Consulta AHB de imagem protegida | zero bits CPU acrescentados |

Os frames usam clear de render pass, cópia para buffer e conferência de pixels antes de present. O consumidor BufferQueue adquire todos os frames; não há lock CPU do buffer do consumidor. Zero pixels incorretos e contadores de falha da GPU estáveis. O probe reproduz COLOR_ATTACHMENT/TRANSFER_SRC, formato sRGB e resolução observados no Faux. [Resultados derivados](../../../data/devices/SM-S926B/2026-10-15-swapchain-usage/public/native-results.json).

**Observação posterior, 15/10:** a tela do Faux, após execução pelo usuário, mostrou 51 verificações contra 48 do sistema e comparação 23% mais lenta, com duas cenas mais rápidas e três mais lentas. A captura e a leitura de logs foram somente leitura. O relatório privado não estava acessível e a média exibida não foi recalculada. [Registro](../../../data/devices/SM-S926B/2026-10-15-cpu-map/public/faux-v033-baseline.json). Scanout físico, jogos e CTS não foram certificados; o controle protegido valida a consulta, sem renderização protegida. O perfil/arquivo de fonte permanece congelado com o status da entrega original, anterior a essa observação.

## Identidade e fonte

- Biblioteca testada: SHA-256 `046e44e5abe7abd2580e50a25235c70ad16685bd677ac8db11daf37fd03728a6`.
- Base: Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, 26.3.0-devel.
- [Perfil](profile.json): série v0.3.2 + `0036-android-ahb-gralloc-usage.patch`; 38 patches, 156 entradas de fonte, 65 inputs Quasar. A única fonte de produção alterada desde v0.3.2 é `src/vulkan/runtime/vk_android.c`.
- ABI do cache e ID RADV mantidos: não houve mudança de shaders ou ISA; os pacotes e bibliotecas têm hashes distintos.
- Build incremental sobre o build Android v0.3.2, recompilando o runtime e religando a biblioteca. A árvore preparada v0.3.3 foi preservada separadamente; o runtime/build v0.3.2 foi restaurado e voltou a produzir exatamente o SHA-256 `8917dc…`.

Para reproduzir: preparar o perfil v0.3.2, aplicar o patch desta pasta e usar `build-radv-android.ps1 -SourceProfile` com este `profile.json`, mantendo o ID `4db399c90940ffef1f5b2f51acdbdf97a210d715`. O empacotador `package-swapchain-usage.py SOURCE BUILD DRIVER OUTPUT --llvm-bin LLVM_BIN` confere a fonte, os patches, os inputs e a identidade do binário testado antes de gerar o ZIP.

A migração Mesa/BCn permanece separada e incompleta. Ela não participa deste binário.
