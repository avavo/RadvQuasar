# Quasar 4 Minimal — v0.2.8 de 14/10/2026

Perfil de limpeza derivado do Quasar 4 Paridade v0.2.7. A série contém os 23 patches do perfil anterior e `0022-remove-unused-jimvulkan-paths.patch`, com hashes fixados no [manifest](profile.json). São 154 entradas verificadas: 153 arquivos presentes e a exclusão da LUT EAC.

Build Android arm64/API 34, NDK r29, glslang 16.6.0 e ACO passou. Driver final: **17.602.432 bytes**, SHA-256 **`4fbedd91977ab98eda689012785e8b84940800f7239ba2e9f111592477352f40`**. O driver Paridade tinha 18.471.488 bytes: redução de **869.056 bytes / 848,7 KiB / 4,705%**. O tamanho foi medido após strip, usando o mesmo procedimento da entrega anterior.

**Build, replay, testes host e validação nativa da GPU passaram para este binário.** O SM-S926B foi conectado e a rodada usou staging separado no app, com hashes conferidos. São 49 controles PASS, oito pares BC1–BC3 byte-idênticos ao Samsung e oito pares com a opção ASTC byte-idênticos ao Paridade. Seis desses pares executam o shader ASTC; os dois controles BC4 mantêm UNORM8, conforme o roteamento existente. Os seis contadores de erro ficaram iguais ao início da rodada. Jogos, CTS e scanout físico não foram testados. [Pacote final local](../../../packages/quasar940-adrenotools/quasar4-minimal-gpu-20261014/README.md).

Os 49 controles cobrem inicialização/capacidades, quatro filas com readback, heap seguro e proteção de pipeline, matrizes cooperativas com grupos de 32/64 invocações, GPA, sete casos de layouts unificados, seis modos de apresentação e regressões BC4–BC7. Estas incluem signed/HDR, filtragem linear, mips, cópia de imagem, restauração de estado, arrays e logging desligado/ligado. Dois controles min/max foram SKIP porque o formato não anuncia essa redução. ASTC é uma transcodificação com perdas: seu controle compara pixels exatos com a versão anterior, sem ampliar a tolerância do oráculo CPU nem tratar diferenças de compressão como equivalência ao formato original.

O perfil testado tinha SHA-256 `8096b2ab6b50223b8b3631c8f271896a4438f1e47d60f7028a645d2a3e215aac`. A atualização posterior altera somente `device_validation` e mantém hashes de fonte, patches, ABI e binário. Esse vínculo é conferido pelo empacotador e o perfil original está preservado na evidência.

Foram retirados os shaders e as tabelas dos carriers antigos BC4→BC3, BC5→EAC e BC7→BC3; sete helpers sem chamadas; o estado do cache `ib_cache` sem produtor/consumidor; a declaração sem corpo de `ac_drm_dump_gpu_status`; e o cache MMR que nunca preenchia suas entradas. A leitura real de registradores pelo ioctl continua. O cache ativo separado `radv_xclipse_ibcache` foi preservado.

Com diagnóstico desligado, a primeira decodificação BC solicita um backing válido de **4 KiB**, em lugar dos 260 KiB do censo completo. Quando as estatísticas são ativadas, o buffer completo de 260 KiB é criado separadamente. Os dois BOs são mantidos até o teardown do dispositivo; a troca de modo não destrói backing usado por comandos anteriores. Sua inicialização é protegida pelo mutex do estado meta. O nível de estatísticas é capturado uma vez por decode e usado na especialização, no backing e no censo. O binding EAC foi retirado; o layout meta usa três bindings. As medições de compilação só leem o relógio quando logging ou profiling precisa delas.

BC1–BC3 continuam nativos. Os quatro shaders mantidos — UNORM8, SNORM8, F16 e ASTC — têm payload SPIR-V **byte-idêntico ao Paridade**, incluindo os decoders signed/HDR. O mapa MGFX2, a inicialização 940, a política de formatos, o packer ASTC e os 39 inputs externos Quasar registrados anteriormente conservaram seus hashes. Copyrights e SPDX dos arquivos retidos foram preservados. A limpeza não elimina a dependência das adaptações SGPU/Mesa/ACO necessárias à 940.

A ABI de cache é `quasar-minimal-abi-bcn-diagnostics-v1`, com uma identidade de build distinta, para separar os pipelines meta e o layout anteriores. O perfil não exige apagar o cache manualmente. Não foi demonstrado ganho de FPS ou redução de RAM total de um jogo.

Os controles host compilaram as funções reais do driver, com mocks apenas para BOs e sincronização. Passaram: backing mínimo, criação sob demanda, 1.000 reutilizações, preservação dos dois backings ao alternar o modo, falhas de alocação e mapeamento, liberação e 16 threads com 4.096 chamadas. O verificador confirmou ausência dos símbolos retirados, preservação dos quatro payloads SPIR-V, ELF AArch64 e inputs externos. O replay integral dos 24 patches coincidiu com o fonte compilado.

Evidências: [limpeza e binário](../../../docs/reports/audits/jimvulkan-cleanup-20261014/public/cleanup-validation.json), [testes host](../../../docs/reports/audits/jimvulkan-cleanup-20261014/public/host-validation.json), [Hash do registro local: log host](../../../docs/reports/audits/jimvulkan-cleanup-20261014/public/log-index.json), [replay](../../../docs/reports/audits/jimvulkan-cleanup-20261014/public/source-replay.json), [GPU e readbacks](../../../docs/reports/audits/jimvulkan-cleanup-20261014/public/gpu/validation.json) e [auditoria anterior](../../../docs/investigations/jimvulkan-minimal-audit-20261014.md).

Em um checkout limpo da base Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`:

```powershell
python quasar/scripts/prepare-quasar4-minimal.py C:/work/mesa-src C:/work/minimal-replay.json
./quasar/scripts/build-quasar4-minimal.ps1 `
  -SourceDirectory C:/work/mesa-src -OutputDirectory C:/work/minimal-build `
  -GlslangDirectory C:/tools/glslang-16.6.0/bin -PythonPackages C:/tools/python-packages
python quasar/scripts/test-minimal-bcn-host.py C:/work/mesa-src C:/work/minimal-host-tests --zig C:/tools/zig/zig.exe
```

O builder aceita `-ApplyProfile` para aplicar e compilar em sequência. Com fonte já preparado, `prepare-quasar4-minimal.py --verify-only` confere a série. O verificador comum também aceita `--profile quasar4-minimal`. Não aplicar novamente os patches históricos sobre este perfil.

Para uma nova build, os resultados devem ser refeitos com seu hash em staging separado, conferindo os contadores e encerrando a rodada em caso de falha. A auditoria comprova a remoção das sobras encontradas; não comprova minimalidade absoluta de toda a pilha. O candidato anterior permanece como registro histórico, com seu estado pendente original.
