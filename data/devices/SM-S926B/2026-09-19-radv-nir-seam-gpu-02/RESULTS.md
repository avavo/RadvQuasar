# NIR emprestado → Quasar → SGPU — execução S926B

**PROVADO NO S926B**, sem retry, em 2026-09-19 18:37:37 UTC.

O cliente foi recompilado com NDK r29 a partir do código final desta etapa. Ele
criou Mesa NIR, manteve ownership no chamador, chamou
`sgpu_pipeline_create_nir_shader()`, destruiu o NIR no chamador e usou o
pipeline Quasar resultante no backend SGPU.

Resultado:

- tentativa de rebind pré-fence: `-EPERM`, antes de ioctl;
- primeiro dispatch: `13579bdf + 1 = 13579be0`, seqno 1;
- troca pós-fence: data handle 2→5 e BO-list 1→2; contexto, IB, shader e
  descriptor BO preservados; dois DWORDs do descriptor corrigidos;
- segundo dispatch: `2468ace0 + 1 = 2468ace1`, seqno 2;
- controle sem dispatch: valor preservado, zero changed words, seqno 3;
- três CS/WAIT com retorno 0; guards limpos, `fault_count=0`, sem hang/reset;
- teardown completo, fd fechado, retirement não adiado;
- marcador final `nir_resource_rebind_gpu=PASS`.

Binário SHA-256:
`004586699D69502889077951D3D0DF6D31E718992DAEB7630A0CC27D562CD386`.
`run.log` SHA-256:
`8D063855DCA198E1A20B91B8EFAFA1CA3DDA36E1DAF8864E9F218EB99D5E95F9`.

Isso prova a fronteira de ownership e o backend Quasar, mas **NÃO PROVA** RADV
ou Vulkan: o processo continua sendo o harness Quasar. `dmesg` foi negado e a
limitação permanece registrada nos artefatos.

Análise completa: [relatório RADV](../2026-09-19-radv-integration-01/RESULTS.md).
