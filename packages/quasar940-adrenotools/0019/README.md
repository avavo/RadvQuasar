# Quasar v0.1.9-0019

ID **Quasar-v0.1.9-0019**, Avavo/Soula, ARM64/API 34, Mesa `26.3.0-devel`
`e1f3f372` + série 0001–0019. [Metadados](meta.json).

Fix de descriptor pool: esgotamento versus fragmentação, cleanup da falha,
tamanho da arena. PROVEN nativamente no S926B; Wrapper + BCn BC1/BC3
passam com 256 MiB adicionais. 220/220 contra 0018; AHB/imports preservados.
**Cuphead/GTA e correção visual com este pacote NOT TESTED.**

ZIP local `C:/Users/usuario/Downloads/AMD_RADV_Quasar_v0.1.9.zip`,
4.387.166 bytes, SHA-256
`0ed2d4c1a1fcb0273280eef7098b6ced35b1799bf44a7f0caab2c762ea751a47`.
SO stripped 18.261.512 bytes, SHA-256
`c99b4b6b2b29f320d507e03cbc2f453f06fa725116f8c929d1ba4470a221c903`.
Só `meta.json` e `vulkan.quasar.so` na raiz. ELF64/AArch64, dependências
Android, libdrm estática. Outputs ignorados, ZIPs antigos preservados.

Para o teste do usuário, foi enviado o [diag2](../0019-diag2/README.md),
com o mesmo fix e o logger. Este ZIP puro ficou no PC.
[Relatório](../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).
