# astc1 — candidato experimental, não release validada

**Continuação 05/10:** [controle UNORM 940 4/4 e transcode BC4/5/7](../../../data/devices/SM-S926B/2026-10-05-astc-device-32/RESULTS.md)
executados sem novos contadores. Qualidade não aprovada; sRGB/mips/arrays/cópias
e estado compute abertos. A sessão RDR2 astc1 não ligou ASTC e forçou BCn pelo
Wrapper; não foi teste de transcode nem de sua qualidade/FPS.

`AMD_RADV_Quasar_v0.2.5_astc1.zip` = geom8 (0001–0031) +
[0032](../../../quasar/radv-integration/mesa-26.3-devel/bcn-astc-20261005/README.md).
ZIP contém `meta.json`, `vulkan.quasar.so` e licença ASTC. Sem Wrapper ou layer
externa. Mantém as esperas modo 1; não inclui o experimento perf1 que falhou.

**Instalar o ZIP sozinho não liga ASTC.** O default é a decodificação geom8.
As duas flags internas são `RADV_XCLIPSE_NATIVE_ASTC=1` (controle nativo,
sem transcode) e `RADV_XCLIPSE_BC_TRANSCODE_ASTC=1` (controle + transcode).
Precisam estar no ambiente do processo antes da criação do dispositivo.
Não foi adicionada propriedade global Android nem alias de camada externa.

Não abrir direto no RDR2 com ASTC habilitado antes dos controles. A hipótese
de descriptor veio do 920: 133/UNORM passou no controle, 161/sRGB continua
**NOT TESTED** no 940. A sonda
`vk-astc-probe` já está compilada para comparar 512 blocos com readback Arm;
depois testar BC emulados, mips/arrays/swizzles/cópias e restauração compute.
Rodar com jogo fechado, um caso por vez, e parar em timeout/erro SGPU.

BC4/5 UNORM e BC7 UNORM/sRGB 2D têm o caminho experimental. BC6H/SNORM/3D
mantêm fallback correto; BC1–BC3 não mudam. **Ainda não é todo BC4–BC7 em ASTC.**
Há perda mensurável no encoder rápido, especialmente BC7. Hardware, aparência
em jogo e FPS com ASTC ativo não foram validados: não afirmar que resolverá os artefatos ou
melhorará 20 FPS. [Resultados](../../../data/devices/SM-S926B/2026-10-05-astc-port-31/RESULTS.md).

Wrappers por driverID podem converter BC antes do Quasar. Conferir logs e
formato recebido antes de interpretar o A/B. Não ligar simultaneamente a
camada BCn externa; não substituir bibliotecas do launcher.
