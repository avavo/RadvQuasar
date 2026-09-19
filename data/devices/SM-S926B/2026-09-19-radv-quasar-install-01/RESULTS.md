# RADV instala e executa código Quasar no Xclipse 940

Data: 2026-09-19. Aparelho: SM-S926B, Android 16, firmware
`S926BXXSHDZH3`, SoC `s5e9945`, serial `RQCWC05E23D`. Execução sem root.

## Resultado

O objetivo compute mínimo foi fechado de ponta a ponta:

`Vulkan app → RADV/SPIR-V → NIR explícito → Quasar → binário RADV → upload
RADV → COMPUTE_PGM_* → fila Vulkan → Xclipse 940 → readback`.

O shader exato foi `B[id] = A[id] + 1`, com dois SSBOs no set 0, grupo local
de 64 e um dispatch `1x1x1`. O log primário registra simultaneamente:

- `vkCreateComputePipelines=VK_SUCCESS`;
- digest Quasar `0x712c88d204ca0b4a` e palavras iniciais conhecidas;
- `program_installed=1`, `compiler=quasar` e `aco_compiled=0`;
- VA de shader real `0xffff800000000000` e configuração enviada ao RADV:
  `RSRC1=0x002c0000`, `RSRC2=0x00000006`, `RSRC3=0x80000030`;
- `vkQueueSubmit=VK_SUCCESS` e `vkQueueWaitIdle=VK_SUCCESS`;
- `lanes=64 wrong=0 guard_violations=0` e `vk_compute=PASS`.

Uma repetição independente produziu o mesmo digest, instalação, fila e
readback. Portanto a prova não depende de uma única execução.

## Como a instalação funciona

O patch `0003-quasar-compute-install.patch` é opt-in por
`RADV_QUASAR_INSTALL=1`. Ele compila a forma de NIR anterior ao pós-processamento
ACO, cria `radv_shader_binary_legacy`, copia a imagem Quasar de 64 KiB, fornece
`exec_size=72` até `s_endpgm` e deixa o fluxo normal do RADV criar/uploadar o
`radv_shader`. A emissão existente do RADV então programa `COMPUTE_PGM_LO/HI`
e os registros de recurso com a VA/configuração desse objeto.

O ABI não é presumido silenciosamente: para esta forma aceita, o passe de
argumentos RADV mediu três user SGPRs e o descriptor set 0 em `s2`, exatamente
o contrato do prólogo Quasar. O instalador recusa outro `user_sgprs`, SGPR de
set, wave size ou bloco local. A busca de `s_endpgm` fica limitada à região
executável antes do bloco capturado em `+0x140`.

O modo de instalação ignora lookup/inserção do cache de shaders porque a opção
experimental ainda não pertence à chave normal do cache. Assim uma entrada ACO
prévia não pode mascarar a prova e o binário Quasar não contamina o cache ACO.

## Prova negativa e regressão

`vk_ssbo_add1.spv`, fora da forma NIR auditada, retornou `-ENOTSUP`; o pipeline
falhou com `program_installed=0 aco_compiled=0 fail_closed=1`. Não houve fallback
ACO. Sem `RADV_QUASAR_INSTALL`, o mesmo ICD preservou o caminho RADV/ACO normal e
o teste de 64 lanes também passou.

O build foi refeito do zero a partir do commit Jim/Mesa auditado
`b14b8774b8b139a6f11f0948e499ab8cef663d14`, aplicando os três patches
versionados. Ninja completou `845/845`. O ELF Android/aarch64 final tem
110.756.360 bytes e SHA-256
`5B595670CA25FD00477EDCF81FFD5AAD50D9AB54073051852A94EDEC0404BEF1`;
o hash conferido no telefone foi idêntico.

## Saúde e limites

O buffer kernel do `logcat` ficou vazio e o filtro disponível não encontrou
fault/reset/hang de GPU. `dmesg` segue negado ao usuário ADB shell, portanto isto
não é uma alegação de observabilidade global do kernel. A evidência positiva é
a conclusão da fila e o readback integral com guardas; a evidência negativa é
limitada ao logcat acessível.

Isto fecha somente o perfil compute mínimo. O backend ainda não é um compilador
Vulkan geral: outras operações, layouts, tamanhos de grupo, múltiplos dispatches
e gráficos continuam fora do subconjunto e devem falhar fechados.

## Reprodução

```powershell
./quasar/scripts/build-jim-radv-reference.ps1 `
  -SourceDirectory C:/caminho/jim-radv-xclipse `
  -OutputDirectory C:/caminho/build-quasar-940-install `
  -GlslangDirectory C:/caminho/glslang-16.6.0/bin `
  -QuasarSourceDirectory C:/caminho/Quasar/quasar `
  -ApplyQuasarOverlay

adb push build-quasar-940-install/src/amd/vulkan/libvulkan_radeon.so `
  /data/local/tmp/radv/libvulkan_radeon_quasar.so
adb shell "cd /data/local/tmp/radv && LD_LIBRARY_PATH=. `
  RADV_QUASAR_INSTALL=1 timeout 40 ./vkc `
  ./libvulkan_radeon_quasar.so ./vk_add1.spv"
```

Arquivos: [execução](run.log), [repetição](repeat.log),
[fail-closed](fail-closed.log), [regressão ACO](aco-regression.log),
[saúde observável](health.log) e [manifest](manifest.json).
