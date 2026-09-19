# Ponte de programa NIR/RADV-shaped — execução S926B

Data UTC: 2026-09-19 19:10. Alvo: SM-S926B (`e2s`), firmware
`S926BXXSHDZH3`. Execução única, sem retry.

## Resultado

**PROVADO NO S926B:** `sgpu_nir_compile_program()` recebeu NIR pertencente ao
chamador, executou lowering → XIR → emitter e produziu 65.536 bytes idênticos
ao programa do pipeline Quasar. Depois da comparação byte a byte, o mesmo
programa foi executado pelo backend SGPU já comprovado.

```text
radv_nir_bridge rc=0 bytes=65536 gpu_opened=0 nir_owned_by_caller=1
radv_nir_program_bridge rc=0 bytes_equal_pipeline=1 bytes=65536 gpu_opened=0
nir_resource_rebind_before rc=0 pass=1 readback=13579be0 seqno=1
nir_resource_rebind_upload rc=0 pass=1 data_handle=5 old_data_handle=2 bo_list=2 old_bo_list=1 seqno=1
nir_resource_rebind_after rc=0 pass=1 readback=2468ace1 seqno=2
nir_resource_rebind_control rc=0 pass=1 readback=2468ace1 seqno=3
nir_resource_rebind_close rc=0 closed=1 deferred=0
nir_resource_rebind_gpu=PASS
```

- tentativa de rebind pré-fence: rejeitada antes de ioctl;
- três `CS_SUBMIT` e três `WAIT_CS`, todos com retorno zero;
- descritor alterado em dois DWORDs e BO-list substituída;
- contexto, IB, shader BO e descriptor BO preservados;
- sete consultas com `fault_count=0`, hangs/reset/flags zerados;
- logcat posterior sem fault/hang/reset/timeout SGPU/Xclipse;
- `dmesg` negado ao usuário ADB shell, como nos marcos anteriores.

Binário AArch64 SHA-256:
`7370D1DE78750771EDE8A39A6B8A358E8D6D5CC1C08609447F5C5CAB9163F773`.

`run.log` SHA-256:
`4E6F89CFDFADE5791BD96F489AB09AEE6A68BEBF7F983A6718A026F1A21338F6`.

## Limite

O NIR desta execução foi criado pelo frontend Mesa do cliente Quasar, não por
um objeto RADV em runtime. Nenhum loader Vulkan, `VkDevice`, `VkPipeline`,
`VkQueue` ou command buffer participou. Portanto:

- ponte de compilador Quasar: **PROVADO NO S926B**;
- overlay dentro do ICD RADV: **PROVADO SOMENTE NO HOST**;
- Vulkan Compute end-to-end: **NÃO PROVADO**.

Os artefatos brutos e JSON de captura estão neste diretório.
