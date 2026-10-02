# diag5-prolog — recorder sobre 0022

Variante separada da produção: 0001–0022 + addon diag3 original +
`progress-observer.patch`. **Sem avail, sem UF0, sem aumento de timeout**.

O delta acrescenta eventos `vs.prolog.bind` (endereços do programa/prolog,
VGPR resource registers, atributos, wave, misalignment, geração do descriptor)
ao ring já existente; eles aparecem no dump de primeiro fault. Consulta o
estado de reset também durante STALL, como no observador diag4. Move a leitura
de relógio para depois do lock do histórico nos dois lugares com underflow
confirmado (`diag_ring_lines`, `diag_forensic`). Não altera PM4, shader,
retorno de submit/wait, fence ou capabilities.

Proveniência de syncobj, snapshots de dependências, contadores de BO/VA/memória,
registradores e pós-falha continuam sendo os do diag3. Não inclui captura de
bytes de shaders/IB nem identifica automaticamente o job culpado. Registradores
globais não atribuem culpa a outro processo.

```sh
git apply <series>/memsync-diag3-20261002/diagnostic-trace.patch
git apply <series>/memsync-diag5-20261002/progress-observer.patch
python <Quasar>/quasar/scripts/verify-diag-addon.py <mesa> <fresh.json> --addon diag5-prolog --production-count 22
ninja -C <build> src/amd/vulkan/libvulkan_radeon.so
```

Replay **22+2 /112 arquivos PASS**, build NDK29/API34 PASS. Depois de reconectar,
logger CPU on/off PASS,403file/384tail/16faults, seis casos vertex PASS e
regressão220/AHB/memória PASS com logger ativo, GTO215 estável. Primeiro ensaio
com SPIR-V ausente foi excluído e repetido em diretório novo. **Game NOT TESTED**.
Diag5 foi sucedido pelo diag6 de captura GPU, fora da produção. Fonte/build
externos devolvidos à produção22, SO idêntico. [Controles novos](../../../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md).

[Resultados e próximo teste](../../../../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md).
