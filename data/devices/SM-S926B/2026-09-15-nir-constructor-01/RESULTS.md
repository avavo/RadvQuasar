# Quasar — construtor SPIR-V/NIR reutilizável

## Resultado confirmado

Fechado o bloqueio registrado em `../2026-09-15-pipeline-nir-01/RESULTS.md`.
Uma API recebe SPIR-V e contrato de recurso, executa Mesa/NIR/lowering/XIR,
emite o programa e devolve o pipeline CPU. O NIR temporário é destruído dentro
do construtor, inclusive quando o lowering rejeita o shader.

```c
struct sgpu_pipeline *pipeline = NULL;
struct sgpu_xir_resource resource = {.set=0, .binding=0, .bytes=65536};
int rc = sgpu_pipeline_create_nir(words, bytes, &resource, &pipeline, dump);
/* rc==0: pipeline owns the program; words/resource may be released.
 * dump is optional. Dispatch uses sgpu_pipeline_dispatch; destroy exactly once. */
```

43 submits no S926B: 20 pelo novo construtor NIR, 20 pela referência legacy
independente e 3 pelo cliente original de pipeline recompilado. São 32 efeitos
de uma palavra e 11 controles sem dispatch. Todos com fence completion,
CS/WAIT raw=0 errno=0, status WAIT=0, guards intactos e readback correto.
76/76 checks host, 12 exports byte a byte iguais à etapa anterior e 166/166
auditorias de evidência. Código próprio compilado com -Wall -Wextra -Werror;
cliente de pipeline legado também passou pela análise estática do script.

## Implementação

- `include/sgpu_pipeline.h`: create_nir, get_shader_ir e copy_program. As duas
  últimas APIs copiam os dados para inspeção/export sem expor armazenamento
  mutável. Erros do construtor deixam *out=NULL quando out é válido.
- `src/sgpu_pipeline_nir.c`: contrato set0/binding0/65536 validado antes de Mesa;
  spirv_to_nir/passes existentes → lowering semântico → destroy NIR → XIR →
  create_xir. dump opcional preserva NIR bruto/canônico, erros e estágios.
- `src/sgpu_pipeline.c`: mantém programa/IR/recurso pertencentes ao objeto e
  prepara o request na CPU. `src/sgpu_pipeline_dispatch.c` contém a chamada
  para submit; header interno define apenas a preparação privada. Isso permite
  construir e testar o pipeline com Mesa no host sem linkar DRM ou usar stub.
- `tools/sgpu-nir-client.c`: usa create_nir tanto no host quanto no Android;
  deixou de coordenar frontend/lowering/destroy diretamente. O main libera o
  pipeline também nas saídas de erro posteriores à criação. Comparação legacy
  continua independente. Na GPU, o mesmo objeto é reutilizado quatro vezes.
- Scripts NIR/submit e Meson atualizados para os arquivos separados. O build
  NIR completo segue pelo script; o alvo Meson legado não incorpora Mesa NIR.
  build-nir-client.ps1 ganhou -ConstructorTests (somente host).

O build do cliente legado precisava incluir sgpu_xir.c devido ao construtor
XIR já adicionado anteriormente. Essa dependência foi corrigida junto com a
inclusão de pipeline_dispatch.c e dos headers nos snapshots/manifests.

## Testes de ownership e falhas

`tests/test_pipeline_nir.c` usa Mesa real, com add-66.spv aceito e multiply.spv
válido em SPIR-V porém rejeitado pelo lowering Xclipse. Mantém um pipeline vivo
enquanto cria/destrói outros 16 e atravessa 16 falhas posteriores ao frontend.
Verifica programa idêntico ao construtor legado, sobrescrita de words/recurso,
rejeições de set/binding/tamanho e argumentos, e export curto sem alterar o destino.
O dump=NULL também foi exercitado. O unitário XIR anterior foi recompilado com
o dispatch separado e passou. Os ciclos são evidência funcional de lifetime;
não foi executado detector de leaks nem injeção de falha de alocação.

Os 76 checks existentes agora atravessam o construtor novo no host: aceites,
rejeições, transformações NIR, framing inválido e proteção de export exclusivo.
A liberação do NIR é registrada antes de criar/publicar o pipeline. Nas cinco
séries Android, a SPIR-V/export/recurso do cliente são sobrescritos antes de
dispatch. Isso confirma que o objeto não depende desses buffers do chamador.

## Evidência GPU e ABI observada

Serial RQCWC05E23D, SM-S926B, firmware S926BXXSHDZH3, hardware s5e9945.
As séries comparativas ocorreram em 2026-09-15, 09:09:38–09:10:14 UTC.
Pasta de cada série: `data/devices/SM-S926B/2026-09-15-nir-constructor-<nome>-01/`.

| Nome | Shader | Readbacks normal / diferente / wrap / controle | Submits |
| --- | --- | --- | --- |
| ssbo0 | byte 0 + 1 | 13579be0 / 2468ace1 / 00000000 / cafedead | 8 |
| ssbo1023 | byte ffc + 1 | mesmos valores | 8 |
| ssbo1024 | byte 1000 + 1 | mesmos valores | 8 |
| ssbo1025 | byte 1004 + 1 | mesmos valores | 8 |
| push66 | push + 66 | 13579c21 / 2468ad22 / 00000041 / cafedead | 8 |
| legacy | pipeline legado push + 66 | 13579c21 / 2468ad22 / controle cafedead | 3 |

Nas cinco séries, cada caminho recebe inputs 13579bdf, 2468ace0, ffffffff e
13579bdf no controle. Há ainda 15 rejeições de binding/range antes de CS no
pipeline NIR e uma no cliente legado. Nenhum novo encoding ou valor ABI.

Context=1; handles IB/output/program/descriptor=1/2/3/4; BO_LIST=1 (4 entradas).
BOs de 65536 bytes, alinhamento 4096; VAs 08000000 / 300080000 / 100240000 /
100050000. IB 1024 bytes, alinhamentos start/size=32. IP=1, instance=0, ring=1;
um chunk ID=1, length_dw=8, flags=0. Fence seqno=1 por WAIT_CS, sem syncobj.
Prazo WAIT de 2 segundos, timeout externo de 40 segundos. Ponteiros de chunks,
deadline, BOs, fixups, IB, errno/raw, estado e teardown estão em run.log.
Cada chamada abre/libera seu próprio contexto/BOs; estes IDs são históricos.

State/state2/page faults consultados antes/depois: hangs/reset/flags/faults=0.
Logcat antes/depois sem indicação de fault/reset GPU. O filtro amplo encontrou
no teste legacy um eco da própria linha ADB contendo "sgpu... timeout 40";
essa linha foi identificada explicitamente pelo teste de auditoria. Dmesg
negado em todas as coletas (exit=1, Permission denied), preservado nos artefatos.

## Proveniência e limites

Universais: Mesa 24.3.4 spirv_to_nir, NIR e passes de canonicalização existentes.
Específicos da Xclipse: lowering restrito, XIR, emissor e ABI SGPU. As formas do
encoder/metadata/descriptor/IB continuam derivadas de evidências anteriores.
Programas são gerados pelo emissor próprio sem abrir arquivo nativo Samsung.
Este trabalho confirma a composição e ownership da API; não descobre ISA nova.

Mantidos compute 1x1x1, escalar u32, um load/iadd/store, output[16], recurso
set0/binding0/65536 e listas observadas de offsets/literais. Layouts, operações
e recursos sem suporte continuam rejeitados. Framing do SPIR-V é verificado;
a API não promete validar módulos arbitrários ou maliciosos antes de Mesa.
Nenhuma alegação nova de GFX10/Adreno ou de compilador genérico.

## Builds, artefatos e reprodução

- Android: quasar/build-nir-constructor-android-20260915-01/sgpu-nir-client,
  SHA256 9D6A320030675575107DDFCF103EED958D33818403410A9EC0A80318EBC07FAF.
- Host: quasar/build-nir-constructor-host-20260915-01; checks em
  data/devices/SM-S926B/2026-09-15-nir-constructor-host-01.
- Unitário Mesa real: quasar/build-nir-constructor-unit-20260915-01/unit.log;
  unitário XIR: quasar/build-nir-constructor-xirunit-20260915-01/unit.log.
- Cliente legado: quasar/build-nir-constructor-legacy-20260915-01,
  SHA256 35D6C350EDC3A8B4FDE983E602B0BC67BC25FE89A6A3544EECF9A5F2096EE579.
- Fontes/headers/flags/hashes nos manifests de build. Inputs.json e run.json de
  cada série guardam entradas, comando, timeout, retornos e hashes dos logs.
- Auditoria nova: quasar/tests/test_nir_constructor_evidence.py (4 testes).

Da raiz C:/Users/alvaro/Documents/radv, sempre com saídas novas:

```powershell
./quasar/scripts/build-nir-client.ps1 -HostOnly -OutputDirectory quasar/build-ctor-repro-host-01
./quasar/scripts/build-nir-client.ps1 -HostOnly -ConstructorTests -OutputDirectory quasar/build-ctor-repro-unit-01
./quasar/scripts/build-nir-client.ps1 -MesaBuild archive/radv-xclipse940/deps-nir-20260907/build-android-repro -OutputDirectory quasar/build-ctor-repro-android-01
./quasar/scripts/build-submit-client.ps1 -Pipeline -OutputDirectory quasar/build-ctor-repro-legacy-01
$python='C:/Users/alvaro/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
& $python quasar/tests/run_nir_host.py --client quasar/build-ctor-repro-host-01/sgpu-nir-client.exe --shader-tools C:/Users/alvaro/AppData/Local/Android/Sdk/ndk/27.0.12077973/shader-tools/windows-x86_64 --output data/devices/SM-S926B/ctor-repro-host-01 --ssbo --ssbo-index1 --ssbo-index2 --folding --algebraic --export-programs --wide-offsets
& ./quasar/build-ctor-repro-unit-01/sgpu-pipeline-nir-test.exe data/devices/SM-S926B/ctor-repro-host-01/add-66.spv data/devices/SM-S926B/ctor-repro-host-01/multiply.spv
./quasar/scripts/test-nir-device.ps1 -Serial RQCWC05E23D -Binary quasar/build-ctor-repro-android-01/sgpu-nir-client -Spirv data/devices/SM-S926B/ctor-repro-host-01/offset-1024.spv -ReferenceSpirv data/devices/SM-S926B/ctor-repro-host-01/add-1.spv -ReportDirectory data/devices/SM-S926B/ctor-repro-ssbo1024-01 -RemoteDirectory /data/local/tmp/quasar_ctor_repro_ssbo1024_01
& $python -m unittest discover -s quasar/tests -p '*evidence.py'
git diff --check
```

Para as outras séries, usar ssbo-read/offset-1023/offset-1025, com add-1 como
referência; para push usar add-66 e omitir ReferenceSpirv. Alterar ambos os
diretórios de saída a cada série. Os comandos realmente executados estão nos
run.json, inclusive a chamada ao cliente legado (3 casos internos).

## Onde parou / próximo bloqueio

SPIR-V → pipeline NIR está encapsulado e validado no host e no aparelho.
O próximo bloqueio de integração é o lifetime dos recursos GPU: o pipeline
reutiliza programa CPU, mas cada dispatch ainda cria BOs/contexto/VM, sem aceitar
BOs persistentes do chamador. Próximo experimento deve manter um recurso vivo
entre dois dispatches e verificar o efeito acumulado com fence/readback/guards,
usando os encodings e o contrato de layout já comprovados. Isso exige separar
criação/destruição de recursos da submissão, antes de ampliar layouts/NIR.
