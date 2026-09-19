# RADV 26 + Quasar NIR shadow — build Android

Data: 2026-09-19. Este experimento é **PROVADO SOMENTE NO HOST**.

## Resultado

O fork `JimVulkan/radv-xclipse` em
`b14b8774b8b139a6f11f0948e499ab8cef663d14` recebeu o overlay versionado em
`quasar/radv-integration/0001-quasar-nir-shadow.patch`. Mesa 26.2.1 foi
configurado para Android/aarch64 API 34 com NDK r29 e terminou 843/843 ações.

O build compilou diretamente no ICD:

- `sgpu_nir_lower.c`;
- `sgpu_nir_bridge.c`;
- `sgpu_xir.c`;
- `sgpu_program.c`.

O símbolo local `sgpu_nir_compile_program` e os diagnósticos
`radv_quasar_shadow` foram encontrados em `libvulkan_radeon.so`. O hook fica em
`radv_compile_cs`, depois de `radv_optimize_nir`: clona o NIR, executa o
compilador Quasar apenas quando `RADV_QUASAR_SHADOW=1`, descarta o programa e
mantém o caminho ACO original.

```text
actions=843/843
artifact_bytes=110514656
artifact_sha256=9F1A00DDCA68979977038DF4CB0E34E8A9E5FA9C7D42A2D5E1268D001D8F1204
quasar_shadow_compiled=1
runtime_switch_default=0
program_installed=0
gpu_tested=0
safe_for_xclipse940=0
```

## Limite

Nenhum loader Vulkan, objeto RADV ou NIR produzido em runtime chamou o hook.
O ICD não foi enviado nem carregado no S926B. O build ainda contém a seleção e
os mapas 920/530 do fork; coincidência de PCI ID `0x73a0` não autoriza o 940.

Próximo gate: perfil físico explícito para chip rev `0x02600200`, seguido do
adapter mínimo de BO/VA/submit/sync. Só então o shadow pode virar instalação de
programa e ser exercitado por um app Vulkan set0/binding0/+1.

Arquivos auxiliares: [manifest](manifest.json) e
[inspeção ELF/símbolos](artifact-inspection.txt).
