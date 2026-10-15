# Quasar v0.3.2 — alocação da swapchain Samsung

Correção isolada sobre a v0.3.1 para `vk::Device::createSwapchainKHR: ErrorInvalidDrmFormatModifierPlaneLayoutEXT`, observado no FauxVkTest. A atualização Mesa e a troca de BCn ficam em andamento separado, conforme orientação do usuário.

A alteração de produção está apenas em `src/vulkan/runtime/vk_android.c`. As consultas gralloc 0 e 1 passam a pedir uso CPU raro em Samsung, obtendo uma alocação linear compatível com o import. A ideia e os switches vêm de [JimVulkan/radv-xclipse, commit e4b202e](https://github.com/JimVulkan/radv-xclipse/blob/e4b202ed06e1cf0170d436e01b0ff633036de7d6/src/vulkan/runtime/vk_android.c), MIT; os avisos foram preservados. A adaptação Quasar evita acrescentar uso CPU quando o dispositivo Vulkan habilitou `protectedMemory`. Essa guarda é conservadora: a consulta antiga não informa se a futura swapchain será protegida.

Padrão habilitado quando `ro.hardware.vulkan=samsung`. `MESA_GRALLOC_LINEAR=0` ou `debug.mesa_gralloc_linear=0` desabilitam o workaround; variável de ambiente não vazia tem precedência. A correção não altera a alocação de AHBs exportados nem reinterpreta buffers externos já alocados.

## Validação observada

No SM-S926B, com o mesmo probe nativo:

| Caso | v0.3.1 | v0.3.2 |
| --- | --- | --- |
| 64×64 UNORM, 16 frames, acquire/release/fence e readback | PASS | PASS |
| 1440×3120 sRGB, import de gralloc e 16 frames | falha `-1000158000` em CreateImage | PASS, zero pixels incorretos |
| 1440×3120 sRGB, workaround desabilitado | — | mesma falha `-1000158000` |
| Dispositivo com protectedMemory, consulta de uso | zero bits CPU | zero bits CPU |

Contadores de falha da GPU ficaram estáveis nas oito execuções registradas. O controle com proteção valida a consulta, sem alocar ou apresentar conteúdo protegido. O probe usa transferências para conferir pixels e acrescenta TRANSFER_DST ao uso COLOR_ATTACHMENT/TRANSFER_SRC observado no Faux; isso mantém a mesma combinação HW_RENDER/HW_TEXTURE na consulta gralloc.

**A execução no próprio FauxVkTest e a apresentação pelo compositor continuam pendentes.** Não se declara que toda a suíte, jogos, CTS ou scanout físico passaram. O ADB voltou durante a retomada e o ZIP foi transferido para Download, com hash conferido. A validação no app fica com o usuário, que pediu para não interagir com ele. [Resultados derivados](../../../data/devices/SM-S926B/2026-10-15-swapchain-fix/public/native-results.json).

## Fonte e reprodução

- Base oficial: Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, 26.3.0-devel.
- Perfil anterior completo + `0035-samsung-swapchain-linear.patch`: 37 patches, 156 entradas de fonte e 65 inputs Quasar fixados no [perfil](profile.json).
- ID de build: `4db399c90940ffef1f5b2f51acdbdf97a210d715`.
- SHA-256 da biblioteca testada: `8917dc613b5d0469e763d7ccaffbdeed675de2eb1eb5aaf51ffd23fc08dd6314`.

Preparar a série da v0.3.1 com `prepare-quasar4-own-residual.py` sobre checkout limpo da base e aplicar o patch desta pasta. O builder aceita a árvore preparada por perfil, sem exigir que o HEAD do repositório pai represente o Mesa:

```powershell
quasar/scripts/build-radv-android.ps1 `
  -SourceDirectory CAMINHO_DA_FONTE_PREPARADA `
  -OutputDirectory NOVA_PASTA_DE_BUILD `
  -SourceProfile quasar/radv-integration/magellan-quasar4-swapchain-fix/profile.json `
  -QuasarSourceDirectory quasar `
  -GlslangDirectory CAMINHO_GLSLANG `
  -PythonPackages CAMINHO_PYTHON_PACKAGES `
  -RadvBuildId 4db399c90940ffef1f5b2f51acdbdf97a210d715
```

`package-swapchain-fix.py SOURCE BUILD DRIVER OUTPUT --llvm-bin LLVM_BIN` confere as fontes, os 37 patches, os inputs externos, a igualdade da biblioteca stripada com a testada e os registros nativos locais antes de empacotar. Os dados brutos ficam locais; a publicação usa derivados com hashes dos originais. O arquivo fonte/evidência contém a fonte alterada, a série completa e os avisos, enquanto a migração para fonte Mesa mantida diretamente no repositório permanece incompleta.
