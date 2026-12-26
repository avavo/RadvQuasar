# Quasar 4 — diagnósticos próprios, v0.2.9

Substituição do bloco de logs e profiling do Minimal por uma implementação do projeto em [quasar_diagnostics.c](../../src/quasar_diagnostics.c) e [quasar_diagnostics.h](../../include/quasar_diagnostics.h). Os seis arquivos antigos foram excluídos da árvore compilada e seus símbolos estão ausentes do ELF. As chamadas passam diretamente ao módulo novo.

Saíram `ac_xclipse_log.h`, `radv_log_helper.c`, `radv_logcat.h`, `radv_cpushare.h`, `vk_xclipse_perf.c` e `vk_xclipse_perf.h`, além da implementação embutida de `radv_cpushare_add` no decoder BC. O delta afeta 33 arquivos Mesa e acrescenta dois inputs externos Quasar. São 25 patches fixados, 155 entradas de fonte — 148 presentes e sete exclusões — e 41 inputs externos conferidos.

O módulo usa configuração publicada com atomics e contadores por thread, sem a tabela global de 24 slots anterior. `CLOCK_THREAD_CPUTIME_ID` mede CPU da thread; `CLOCK_MONOTONIC` mede tempo decorrido. Os escopos de CPU podem se sobrepor, como decode/pipeline/compilação; os relatórios apresentam valores e contagens, sem somá-los em um veredito sobre o gargalo. `present_markers` conta pontos de instrumentação e não representa medição de FPS.

Com logs e profiling desligados, os controles host confirmaram que argumentos dos logs e leituras de relógio da instrumentação são evitados. O nível vindo de propriedade Android é atualizado a cada 4.096 consultas por thread, incluindo a transição para desligado. A interface verifica formatos de `printf` na compilação; foram corrigidos dois logs que usavam formatos de 32 bits para valores de 64 bits.

| Controle principal | Compatibilidade | Efeito |
| --- | --- | --- |
| `QUASAR_LOG=0/1/2` | `RADV_XCLIPSE_LOG` | Desligado, diagnóstico ou trace detalhado. |
| `QUASAR_PROFILE=0/1` | `RADV_XCLIPSE_PERF` | Submissão, espera, pipelines e markers. |
| `QUASAR_PROFILE_CPU=0/1` | `RADV_XCLIPSE_CPU_PROFILE` | Escopos de CPU do driver. |
| `QUASAR_PROFILE_MS=N` | `RADV_XCLIPSE_PERF_MS` | Janela de 1–60.000 ms; padrão 2.000 ms. |

A variável principal tem precedência. Logs também aceitam `debug.quasar.log` e, em sua ausência, `debug.radv_xclipse_log`. Profiling e janela aceitam `debug.quasar.profile`/`debug.quasar.profile_ms`, com fallback para `debug.radv_xclipse_perf`/`debug.radv_xclipse_perf_ms`. Profiling explicitamente habilitado emite relatórios mesmo com `QUASAR_LOG=0`. As compatibilidades são entradas de configuração da implementação nova.

Build Android arm64/API 34, NDK r29 e replay integral passaram. O driver tem **17.600.128 bytes**, SHA-256 **`92d6931ae19213cbbda8fa12a335c4f60ccdcab016223452b55eea2b0f940167`**: 2.304 bytes menor que o Minimal. Os quatro payloads SPIR-V, os mapas de registradores, os formatos e as funções de lifetime dos buffers BC mantiveram os bytes do perfil anterior. A identidade de build é própria; a ABI dos recursos BC permanece a mesma.

Passaram nove cenários host, incluindo 64 threads e 128.000 eventos no laço concorrente, precedência de configurações, propriedades, truncamento seguro, saturação e isolamento das janelas. No SM-S926B passaram **53 controles nativos**, oito pares BC1–BC3 byte-idênticos ao Samsung e oito pares com a opção ASTC byte-idênticos ao Minimal. Seis desses pares usam o shader ASTC e dois verificam BC4/UNORM8. Dois controles min/max foram SKIP porque a capacidade não é anunciada.

O teste nativo separou aproximadamente 30,13 ms de espera de 17,34 µs de CPU e verificou 64 relatórios isolados. Os contadores de erro da GPU permaneceram no valor inicial: `GHG_S=1`, `GPF_S=1`, demais quatro zero. Jogos, CTS, FPS, RAM total e scanout físico não foram avaliados.

Esta etapa substitui os diagnósticos. Entre os arquivos fixados, seis continuam com copyright explícito de JimVulkan: mapa MGFX2, módulo BC, GLSL BC e três passes NIR. Também permanecem adaptações em arquivos compartilhados com Mesa/AMD, com os avisos de autoria existentes.

[Verificação da substituição](../../../docs/reports/audits/quasar-owned-diagnostics-20261014/public/replacement-validation.json) · [Host](../../../docs/reports/audits/quasar-owned-diagnostics-20261014/public/host-validation.json) · [GPU](../../../docs/reports/audits/quasar-owned-diagnostics-20261014/public/gpu/validation.json) · [Pacote local](../../../packages/quasar940-adrenotools/quasar4-own-diag-20261014/README.md).

O perfil testado está preservado em `gpu/profile-tested.json`. A atualização posterior muda somente `device_validation`, sem recompilar ou trocar o binário. O empacotador compara os perfis e confere hashes dos registros, logs e readbacks.

Em um checkout limpo da base Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`:

```powershell
python quasar/scripts/prepare-quasar4-own-diag.py C:/work/mesa-src C:/work/own-diag-replay.json
./quasar/scripts/build-quasar4-own-diag.ps1 `
  -SourceDirectory C:/work/mesa-src -OutputDirectory C:/work/own-diag-build `
  -GlslangDirectory C:/tools/glslang-16.6.0/bin -PythonPackages C:/tools/python-packages
python quasar/scripts/test-quasar-diagnostics.py C:/work/own-diag-host --zig C:/tools/zig/zig.exe
```

O builder aceita `-ApplyProfile` para aplicar e compilar. O diretório Quasar com os 41 inputs fixados precisa acompanhar a reprodução. Uma nova build exige validação própria; os resultados acima pertencem ao hash publicado.
