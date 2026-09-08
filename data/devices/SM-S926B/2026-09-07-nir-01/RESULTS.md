# Frontend NIR offline — sessão iniciada em 2026-09-07

Mesa 24.3.4 `spirv_to_nir` e NIR foram compilados para Windows e Android.
O cliente Windows executou tradução real, dump NIR, lowering Xclipse e emitter.
Esta pasta NÃO contém evidência de execução GPU.

- `host-first-add1.log`: primeira tradução NIR, rejeitada porque o lowering
  ainda esperava variável SSBO direta. Retorno do processo 1.
- `host-descriptor-add1.log`: corrigida a compreensão da cadeia universal
  `vulkan_resource_index -> load_vulkan_descriptor -> deref_cast`; comparação
  IR e programa com o parser antigo passou. Retorno 0.
- `host-tests-01`: 22 verificações passaram; sem checksum da variante com cópias.
- `host-tests-02`: 23/23 verificações, incluindo checksum igual entre cópia e
  expressão direta. Seis literais com IR/programa iguais ao frontend antigo;
  cópias locais aceitas só pelo NIR; 14 rejeições de shaders SPIR-V válidos,
  framing inválido rejeitado antes do Mesa. stdout/stderr, comandos, retornos,
  fixtures GLSL/SPIR-V e hashes preservados.
- `evidence-tests-01.log`: 93 auditorias de evidência passaram (88 anteriores + 5).
- `mesa-repro-build.log`: rebuild Android do Mesa em diretório novo passou.
- `dependency-build-history/`: logs de configuração/build iniciais, inclusive
  falhas shader-cache sem compressão, `nm` ausente, headers privados Android,
  PATH Ninja e `synchronization` no Windows. As correções foram configuração,
  headers adaptadores NDK e opção Mesa Windows sem futex, não patches de ISA.

O primeiro build do cliente Android (`build-nir-android-20260907-01`) falhou
com exit 1 em `_GNU_SOURCE macro redefined [-Werror,-Wmacro-redefined]`,
pois `sgpu_submit.c` já define a macro. O build script passou a retirar apenas
essa definição duplicada para esse source; builds seguintes passaram sem
editar o backend. O manifesto do primeiro cliente host tinha consulta de
versão Zig inválida (`zig --version`); corrigida para `zig cc --version`
nos builds seguintes. Diretórios anteriores foram mantidos.

`-ENOTSUP` é -129 no host Windows/MinGW e -95 no Android; isso não é uma ABI
nova SGPU. Logs de frontend são distintos dos raw returns/errno dos ioctls.

O cliente host final deste conjunto é `build-nir-host-20260907-04/sgpu-nir-client.exe`,
SHA256 `44534CE062AFE9C8D17A999EDE9C62D4FDD7A7D94B3243ECDD655C125CAF5CE9`.
O caso `copy` foi executado com `--nir-only`, sem fallback para o parser antigo.
`program_fnv1a64` é um checksum de comparação, não hash criptográfico/prova GPU.

A validação no S926B ocorreu depois que o usuário reconectou o ADB em 2026-09-08.
Estado vigente, comandos completos e limites:
[relatório integrado NIR/GPU](../2026-09-08-nir-gpu-01/RESULTS.md).
