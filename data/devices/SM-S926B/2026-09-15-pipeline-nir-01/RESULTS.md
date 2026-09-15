# Quasar — cliente NIR integrado ao pipeline reutilizável

## Resultado confirmado em 2026-09-15

Fechado o bloqueio registrado em `../2026-09-14-quasar-pipeline-xir-01/RESULTS.md`:

SPIR-V → Mesa spirv_to_nir → NIR → lowering restrito → XIR →
sgpu_pipeline_create_xir → programa pertencente ao pipeline →
sgpu_pipeline_dispatch → SGPU CS → WAIT/fence → readback correto.

40 submits no SM-S926B: 20 pelo objeto de pipeline e 20 pela referência legacy
independente. Cinco objetos reutilizados quatro vezes cada, depois de sobrescrever
a SPIR-V, XIR, contrato de recurso e buffer de programa do cliente com 0xa5.
São 30 efeitos de uma palavra e 10 controles sem dispatch, com fence em todos.
Houve 15 rejeições de contrato antes de CS (set, binding e tamanho, por objeto).

76/76 checks NIR host; os 12 programas exportados são idênticos aos da etapa
2026-09-14-quasar-host-01. Teste C de ownership/contrato passou; 162/162 auditorias
de evidência passaram, incluindo as 159 anteriores. Código próprio host e Android
compilado com -Wall -Wextra -Werror. git diff --check sem problemas.

## Mudança pequena e contrato

- `quasar/tools/sgpu-nir-client.c`: o caminho Android NIR cria um único pipeline
  a partir da XIR e o reutiliza em quatro dispatches. O caminho legacy continua
  emitindo e submetendo diretamente para comparação independente. O cliente
  verifica errno de CS/WAIT e status WAIT, além de fence/memória/guards/estado.
- `quasar/src/sgpu_pipeline.c`: dispatch confere set/binding/range contra a cópia
  do recurso que pertence ao objeto. Erros de argumentos do construtor zeram
  `*out` quando o ponteiro de saída é válido. Programa e XIR continuam imutáveis.
- `quasar/scripts/build-nir-client.ps1`: build Android inclui pipeline.c e seu
  header nos snapshots e manifest. Host de inspeção/export continua usando XIR
  diretamente; o unitário separado testa o objeto com submit substituído por stub.
- `quasar/tests/test_pipeline_xir.c`: sobrescrita dos dados originais, programa
  byte a byte, rejeições antes de submit e erros de argumentos.
- `quasar/tests/test_pipeline_nir_evidence.py`: auditoria dos novos logs/hashes,
  resultados de memória/fence, reuso, diagnósticos e regressão dos exports.

O construtor XIR e a opção SSBO sem split_metadata já existiam na etapa anterior.
Aqui esse caminho foi conectado e executado. Push usa o split de metadata já
observado, com original zerado; o legacy de comparação usa metadata original.
SSBO usa metadata original. Isso está explícito nos logs metadata_mode.

## Hardware e resultados

S926B / RQCWC05E23D / S926BXXSHDZH3 / s5e9945. Execuções entre
09:00:23 e 09:01:22 UTC de 2026-09-15. Cada série contém quatro casos no pipeline
e os mesmos quatro no legacy. Os inputs são 13579bdf, 2468ace0, ffffffff e
13579bdf no controle sem dispatch.

| Série em data/devices/SM-S926B | Input shader | Readbacks normal / diferente / wrap / controle |
| --- | --- | --- |
| 2026-09-15-pipeline-nir-ssbo0-01 | SSBO byte 0 + 1 | 13579be0 / 2468ace1 / 00000000 / cafedead |
| 2026-09-15-pipeline-nir-ssbo1023-01 | SSBO byte ffc + 1 | mesmos quatro valores |
| 2026-09-15-pipeline-nir-ssbo1024-01 | SSBO byte 1000 + 1 | mesmos quatro valores |
| 2026-09-15-pipeline-nir-ssbo1025-01 | SSBO byte 1004 + 1 | mesmos quatro valores |
| 2026-09-15-pipeline-nir-push66-01 | push + 66 | 13579c21 / 2468ad22 / 00000041 / cafedead |

CS_SUBMIT raw=0 errno=0; WAIT_CS raw=0 errno=0 e status=0. Changed_words=1
com dispatch e 0 nos controles; bad_guards=0. Context state/state2/page faults
consultados antes/depois, hangs/reset/flags/state2_flags/fault_count=0.
Nenhum match do filtro de faults/hangs/resets/timeouts GPU nos logcats coletados
antes/depois (filtro exato no teste de evidência). Dmesg retorna Permission denied,
exit=1, preservado; sua ausência limita a inspeção dos logs kernel.

Por submit: context=1; handles IB/output/program/descriptor=1/2/3/4; BO_LIST=1
com quatro entradas; cada BO 65536 bytes e alinhamento 4096. VA IB=08000000,
output=300080000, program=100240000, descriptor=100050000. IB=1024 bytes,
alinhamentos start/size=32. IP=1/instance=0/ring=1; available=7. Um chunk ID=1,
length_dw=8, flags=0. Fence seqno=1 via WAIT_CS, sem syncobj. WAIT com prazo de
2 segundos e timeout externo de 40 segundos. Ponteiros de chunks, deadline
absoluto, fixups, caches, IB completo, raw returns, estados e teardown constam
dos run.log. IDs são históricos: cada chamada libera os próprios recursos.

## Componentes universais, específicos e limites de evidência

Mesa 24.3.4 spirv_to_nir, NIR e passes de canonicalização são reutilizados sem
alterar upstream. Lowering semântico, XIR, emissor e submit SGPU são específicos
do perfil Xclipse implementado. Esta mudança não descobre novos valores de ABI
nem opcodes; confirma ownership e contrato do objeto sobre hardware já observado.

Os programas são emitidos pelo código próprio, sem carregar programa nativo
capturado. As formas do encoder, metadata, descriptor e IB têm origem em evidência
de capturas anteriores; a integração não transforma esses encodings em ISA
genericamente decodificada. Hipóteses de endereçamento continuam com os limites
anteriores. Nenhuma interpretação Adreno/GFX10 foi introduzida.

Permanecem os limites de NIR: compute 1x1x1, escalar u32, um load + iadd + store,
output[16], set0/binding0, recurso 65536, offsets/literais da lista observada.
Set/binding novos, buffers maiores neste caminho e operações sem encoding
continuam rejeitados. Não há graphics/WSI/ACO nem alocação de registradores geral.

## Artefatos e reprodução

Build Android: `quasar/build-pipeline-nir-android-20260915-01/sgpu-nir-client`
SHA256 A271D6A657A723927C06E7E436FAD11FFCE63E030CEAB349F42E816CD581FF71.
Manifest inclui fontes, headers, flags, bibliotecas e hashes. Build host:
`quasar/build-pipeline-nir-host-20260915-01/`; checks:
`data/devices/SM-S926B/2026-09-15-pipeline-nir-host-01/`.
Unitário/snapshot/log: `quasar/build-pipeline-xir-unit-20260915-01/`.
Os inputs.json de cada série guardam hashes/paths; run.json guarda comando
exato, exit code e SHA256 do log. Resultados anteriores não foram substituídos.

Da raiz C:/Users/alvaro/Documents/radv; escolher saídas novas a cada reprodução:

```powershell
./quasar/scripts/build-nir-client.ps1 -HostOnly -OutputDirectory quasar/build-pipeline-repro-host-01
./quasar/scripts/build-nir-client.ps1 -MesaBuild archive/radv-xclipse940/deps-nir-20260907/build-android-repro -OutputDirectory quasar/build-pipeline-repro-android-01
$python='C:/Users/alvaro/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
& $python quasar/tests/run_nir_host.py --client quasar/build-pipeline-repro-host-01/sgpu-nir-client.exe --shader-tools C:/Users/alvaro/AppData/Local/Android/Sdk/ndk/27.0.12077973/shader-tools/windows-x86_64 --output data/devices/SM-S926B/pipeline-repro-host-01 --ssbo --ssbo-index1 --ssbo-index2 --folding --algebraic --export-programs --wide-offsets

$ErrorActionPreference='Stop'
$shaderRoot='data/devices/SM-S926B/pipeline-repro-host-01'
foreach($name in @('ssbo-read','offset-1023','offset-1024','offset-1025')) {
 ./quasar/scripts/test-nir-device.ps1 -Serial RQCWC05E23D -Binary quasar/build-pipeline-repro-android-01/sgpu-nir-client -Spirv "$shaderRoot/$name.spv" -ReferenceSpirv "$shaderRoot/add-1.spv" -ReportDirectory "data/devices/SM-S926B/pipeline-repro-$name-01" -RemoteDirectory "/data/local/tmp/quasar_pipeline_repro_${name}_01"
 # Inspecionar logcat/context da série antes de prosseguir se houver falha.
}
./quasar/scripts/test-nir-device.ps1 -Serial RQCWC05E23D -Binary quasar/build-pipeline-repro-android-01/sgpu-nir-client -Spirv "$shaderRoot/add-66.spv" -ReportDirectory data/devices/SM-S926B/pipeline-repro-push66-01 -RemoteDirectory /data/local/tmp/quasar_pipeline_repro_push66_01

New-Item -ItemType Directory quasar/build-pipeline-repro-unit-01
& ./archive/radv-xclipse940/deps-nir-20260907/zig-python/ziglang/zig.exe cc -target x86_64-windows-gnu -std=c11 -Wall -Wextra -Werror -O2 -g -Iquasar/include quasar/src/sgpu_pipeline.c quasar/src/sgpu_xir.c quasar/src/sgpu_shader.c quasar/src/sgpu_program.c quasar/tests/test_pipeline_xir.c -o quasar/build-pipeline-repro-unit-01/test_pipeline_xir.exe
& ./quasar/build-pipeline-repro-unit-01/test_pipeline_xir.exe
& $python -m unittest discover -s quasar/tests -p '*evidence.py'
git diff --check
```

## Onde parou / próximo bloqueio técnico

Objeto de pipeline XIR integrado ao cliente e validado em GPU. O próximo ponto
de integração é oferecer um construtor NIR reutilizável que aceite SPIR-V e
contrato de recurso e devolva o pipeline, encapsulando frontend/lowering/destroy
hoje coordenados pelo cliente. O construtor `sgpu_pipeline_create` ainda usa o
parser legado. Recursos GPU continuam novos por submit; esta etapa reutiliza
somente o objeto CPU/programa. Um backend com BOs persistentes exigirá outro
contrato de lifetime/binding e validação própria.
