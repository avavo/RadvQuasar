# Quasar — XIR com byte offsets e vínculo de recurso explícito

## Resultado

Nova etapa implementada e validada no SM-S926B:

SPIR-V → Mesa spirv_to_nir → NIR → lowering semântico restrito existente →
**XIR própria com byte offsets** → emitter existente → SGPU CS → WAIT/fence →
readback correto. Sem arquivo de programa Samsung como entrada.

40 submits nesta etapa:20 via NIR/XIR e20 pela referência legacy,30 com efeito
de uma palavra e10 controles.76/76 checks host,17 casos unitários positivos e31
negativos da XIR,159/159 auditorias. NIR e domínio de offsets não ampliados.

Após o pedido para mudar de ponto, não seguimos ampliando BOs. O último ciclo
de addressing confirmado está em ../2026-09-14-ab-resource256-01/RESULTS.md.
0x3fffc foi apenas preparado, não enviado à GPU; sua liberação experimental foi
retirada. Estado explícito em ../2026-09-14-ab256-lastword-01/RESULTS.md.

## Implementação e separação das camadas

Código ativo agora em quasar/ (migração documentada separadamente).

- include/sgpu_xir.h e src/sgpu_xir.c: representação hardware-facing restrita
  load/add/store escalar. Guarda input kind, scalar_bytes, add_constant e
  operandos load/store com set/binding/byte_offset, sem VA absoluta, registros,
  descritores codificados ou opcodes nativos.
- sgpu_xir_resource é separado do shader: set/binding/tamanho disponíveis
  no momento de emissão. Neste caminho NIR, apenas set0/binding0/65536 admitidos.
- sgpu_xir_lower normaliza o índice da antiga sgpu_shader_ir para byte offset,
  depois de validar estágio/perfil, tamanho local, saída e overflow da conversão.
- sgpu_xir_emit revalida a IR e o vínculo; checks de bounds usam subtração após
  conferir tamanho, evitando overflow offset+access. Recusa formatos/recursos
  não suportados antes de alterar o destino. Delega ao encoder existente.
- tools/sgpu-nir-client.c usa a XIR no caminho novo. A conversão bytes→índice
  ocorre somente na adaptação para a API diagnóstica de seed/readback do submit.
- scripts/build-nir-client.ps1 compila/snapshotta o novo módulo/header. Meson
  common inclui XIR, mas o build NIR completo continua no script PowerShell.

O parser SPIR-V antigo e a estrutura semântica antiga não foram substituídos;
geração legacy continua chamando o emitter anterior para comparação independente.
A API reutilizável sgpu_pipeline antiga ainda não migrou para NIR/XIR.

## Contrato e limites

SSBO offsets NIR/XIR:0,4,8,16,252,256,4092,4096,4100 bytes; saída64 bytes.
Load/store uint32, local1x1x1, +1; +2 somenteinput0. Push tem offset0 e os
literais aceitos pelo frontend existente. O emitter/XIR preserva a capacidade
legacy de literais>=65, mas NIR mantém sua whitelist anterior: isso não amplia
os shaders aceitos pelo NIR. Set/binding do operando push são campos reservados
zero; input kind distingue push de um loadSSBO.

Recusados: outro binding/set, recurso com range diferente, vetores/larguras
não suportadas, output diferente, inputs não enumerados, composição aritmética
desconhecida, desalinhamento, overflow e OOB. IR/destino intactos na rejeição.
Perfis nativos128/256KiB continuam separados, opt-in; não entram automaticamente
no caminho novo. Não há offsets arbitrários nem resource lowering genérico.

Mesa reutilizado: frontend spirv_to_nir/NIR/passes de canonicalização existentes,
sem alterações no source upstream24.3.4. Não integramos nir_lower_explicit_io
nesta etapa: a validação de deref/layout anterior permanece. Byte offsets são
normalizados apenas do perfil stride4 já conferido pelo lowering atual.

## Evidência host e hardware

quasar/tests/test_xir.c:17 positivos e31 negativos, incluindo comparação exata
ao emitter antigo, guarda após os65536 bytes e saída intacta em rejeições.
12 exports de programas dos checks NIR são idênticos byte a byte aos exports
anteriores à XIR (ab256-nir-host-01). A camada não inventou novos encodings.

Pastas GPU prefixo2026-09-14-quasar-xir-, sufixo-02:

| Série | Novo caminho | Referência | Casos |
| --- | --- | --- | --- |
|ssbo0|SSBO byte0, forma A|legacy push+1|4+4|
|ssbo1023|SSBO byteffc, forma A|legacy push+1|4+4|
|ssbo1024|SSBO byte1000, forma B|legacy push+1|4+4|
|ssbo1025|SSBO byte1004, forma B|legacy push+1|4+4|
|push66|NIR/XIR push+66|legacy push+66|4+4|

Inputs13579bdf,2468ace0,ffffffff e controle semdispatch. SSBO+1 produz13579be0,
2468ace1,00000000; push66 produz13579c21,2468ad22,00000041. Controles mantêm
cafedead. Fence completa; CS/WAIT raw0 errno0, WAIT status0; guards0; um efeito
de palavra comdispatch, nenhum semdispatch. Resultados NIR/legacy equivalentes.

Context1, handles1/2/3/4, list1; BOs65536; outputVA300080000, program100240000,
descriptor100050000; IB08000000/1024 bytes/alinhamento32; IP1 instance0 ring1,
chunkID1 length_dw8, flags0; seqno1/WAIT_CS, semsyncobj. WAIT2s e timeout externo40s.
Logs guardam XIR, IB completo, VA, fixups, caches, raw returns, estados e teardown.
Nenhuma nova submissão PM4 foi inventada. Templates/IB ainda capture-derived;
programas são gerados sem arquivos nativos de entrada.

Hang/reset/flags/state2_flags/fault_count0 antes/depois. Logcat acessível sem
indício de GPUfault/reset; dmesg negado/exit1 preservado. Não afirmamos que logs
kernel inacessíveis estavam limpos. S926B/RQCWC05E23D/S926BXXSHDZH3.

Primeira tentativa quasar-xir-ssbo0 falhou na criação do diretório remoto:
ADB device not found/exit1, sem push/CS. Logs preservados; após reconexão,
novas pastas-02 usadas. Não foi retry de um submit com completion desconhecida.

## Reprodução e builds

Da raiz, usando sempre novas saídas:

```powershell
./quasar/scripts/build-nir-client.ps1 -HostOnly -OutputDirectory quasar/build-xir-repro-host-01
./quasar/scripts/build-nir-client.ps1 -MesaBuild archive/radv-xclipse940/deps-nir-20260907/build-android-repro -OutputDirectory quasar/build-xir-repro-android-01
```

Build GPU testado: quasar/build-quasar-android-20260914-01. Fonte/headers/flags
e bibliotecas nos manifests. Host principal:build-quasar-host-20260914-01;
rebuild após mover o cache:build-quasar-archived-deps-host-20260914-02.
Checks76/76 em ../2026-09-14-quasar-host-01 e quasar-archived-host-01.
Código próprio compilado com -Wall -Wextra -Werror. O primeiro relink Zig após
mover o cache exibiu warnings do runtime upstream libunwind; não foram erros
do código próprio. Rebuild subsequente registrado em quasar-rename-01/
archived-cache-rebuild.log. Não descrevemos todo o runtime como warning-free.

Executar test-nir-device.ps1 com Binary acima, shader do host e ReferenceSpirv
add-1.spv para SSBO. Em push66 omitir ReferenceSpirv. Comandos completos usados
em inputs.json/run.json de cada pasta-02. Executar run_nir_host.py com
--ssbo --ssbo-index1 --ssbo-index2 --folding --algebraic --export-programs
--wide-offsets; teste de evidência via python -m unittest discover -s quasar/tests
-p '*evidence.py'. Unitário: Zig cc com sgpu_program.c,sgpu_xir.c,test_xir.c,
-I quasar/include e -std=c11 -Wall -Wextra -Werror -O2. git diff --check passou,
incluindo inspeção específica dos novos arquivos que ainda não estão no índice.

## Próximo bloqueio técnico

A primeira API reutilizável de pipeline agora aceita XIR e valida/copia o
recurso antes de publicar o programa; evidência host-only em
`../2026-09-14-quasar-pipeline-xir-01/RESULTS.md`. Ainda falta ligar o cliente
NIR a essa API e repetir o submit Android usando o objeto de pipeline. Só depois
desse teste devemos introduzir layouts novos ou offsets arbitrários. Frontend,
IR, encoder e resource binding já têm fronteiras testáveis para a integração.
