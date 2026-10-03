# Validação local — 2026-09-06

> Histórico arquivado em 2026-10-03; [estado vigente](../../../docs/current-status.md).

Executado no Windows, com os arquivos locais fornecidos:

- `scripts/build-android.ps1 -Analyze`: cinco executáveis compilados para
  AArch64/API 34 com NDK `27.0.12077973`, `-Wall -Wextra -Werror`, sem diagnósticos
  do analisador estático Clang.
- `scripts/test-host.ps1`: **13 testes passaram**. Sete executam funções C
  portáveis via DLL no PC e validam a captura Vulkan; seis auditam instruções e
  hashes dos dois binários antigos. O teste de VA inclui 2.000 casos aleatórios
  de intervalo válido e seus correspondentes casos sem espaço suficiente.
- `llvm-readelf`: probes de memória/importação são ELF64 AArch64; dependências
  declaradas são `libdl.so` e `libc.so`. O probe direto não carrega libdrm vendor.
- `build-android/build-manifest.json`: cinco hashes de executáveis conferidos e
  dois headers Samsung registrados; `deviceTestsRun` permanece `false`.
- `adb devices -l`: nenhum dispositivo listado.

Não executado: testes Android/GPU, importação real dos novos binários, CS/fence,
compute, WSI, Eden e o fluxo Meson. Os testes locais não simulam nem comprovam
o comportamento do kernel SGPU. Não há validação de cleanup de ioctl no aparelho.

Os binários antigos e a biblioteca vendor foram preservados. Os novos executáveis
estão em `build-android/`, e o código-fonte dos substitutos está em `tools/` e `src/`.
