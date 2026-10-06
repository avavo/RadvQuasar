# perf5 — perf4 + revisão do compilador (0036), experimental

`AMD_RADV_Quasar_v0.2.5_perf5.zip` = astc1 (0001–0032) +
[0033 ADPF](../../../quasar/radv-integration/mesa-26.3-devel/adpf-hints-20261006/README.md) +
[0034 CPU](../../../quasar/radv-integration/mesa-26.3-devel/cpu-path-20261006/README.md) +
[0035 GPU](../../../quasar/radv-integration/mesa-26.3-devel/gpu-path-20261006/README.md) +
[0036 compilador](../../../quasar/radv-integration/mesa-26.3-devel/compiler-isa-20261006/README.md).

O 0036 faz as opções de ALU do NIR seguirem a ISA GFX11 que o ACO emite. Com isso deixa de gerar o
produto escalar inteiro de 16 bits, que o 940 não tem, e passa a usar o de 8 bits de sinal misto, que ele
tem. Também acrescenta o knob `RADV_XCLIPSE_DELAY_ALU=1` para A/B do `s_delay_alu`.

| Item | Valor |
| --- | --- |
| ZIP | 4.211.552 bytes, sha256 `014d576342faeee56f9db4892154ff41f5e7ba4f9e11e82091682829770db350` |
| `vulkan.quasar.so` | 18.355.640 bytes, sha256 `e6bafe68aee32442a96d0661b34176265b068d9edddf2c8b6dc40edd27b5b876` |
| Onde | `C:/Users/usuario/Downloads/` e `/sdcard/Download/` (só copiado, não instalado) |

Knobs disponíveis (todos no container):

- `RADV_XCLIPSE_ADPF=0|1` (padrão 1) e `RADV_XCLIPSE_ADPF_FPS` (padrão 30);
- `RADV_XCLIPSE_CBFLUSH=all|meta|off` (padrão `all`);
- `RADV_XCLIPSE_HANG_WA=1|2` (padrão 1);
- `RADV_XCLIPSE_DELAY_ALU=0|1` (padrão 0).

Mudar `RADV_XCLIPSE_DELAY_ALU` recompila os shaders na primeira execução (entra na chave do cache).
Os knobs de runtime (ADPF, CBFLUSH, HANG_WA, PWS, PREFETCH) **não** invalidam mais o cache de shader. **Não testado no aparelho.**
