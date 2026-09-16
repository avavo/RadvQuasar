# Quasar: NIR conectado à sessão SGPU persistente — 2026-09-15

## Resultado e ponto de partida

O estágio anterior (`2026-09-15-session-01`) comprovou persistência de BOs e
SSBO[16] += 1 pelo emissor nativo. Faltavam somente aceitar esse perfil exato
no lowering NIR/XIR e conectar o pipeline à abertura de sessão SGPU.

Agora foi observado no SM-S926B, firmware S926BXXSHDZH3:

SPIR-V → Mesa spirv_to_nir → NIR → lowering Xclipse → XIR → emissor próprio →
sessão persistente → CS → fence → readback correto em dois dispatches e controle.

O pipeline CPU é destruído antes do primeiro CS. O shader/recurso fornecidos
pelo chamador são sobrescritos antes de abrir a sessão. A sessão mantém os
mesmos quatro BOs, contexto e BO_LIST; sem escrita CPU no output entre steps.
Não foi carregado programa nativo capturado da Samsung nem feita nova captura.

## Implementação mínima

- `sgpu_nir_lower.c`: aceita input_index16 apenas no perfil +1/output16 já
  observado. Índices15/17, +2 com alias, volatile e múltiplas stores rejeitados.
- `sgpu_xir.c`: aceita byte64 e encaminha ao emissor in-place existente, em vez
  de ampliar o emissor geral que continua recusando alias. Nenhum opcode novo.
- `sgpu_pipeline.c`: marca ssbo_inplace para esse par load/store validado.
- `sgpu_pipeline_session.c` e declaração em `sgpu_pipeline.h`: nova
  `sgpu_pipeline_session_open`; valida set/binding/range, sobe programa/recurso
  uma vez e entrega uma sessão que pode sobreviver ao pipeline CPU.
- `tools/sgpu-nir-session-client.c`: exercita o construtor NIR, compara o programa
  inteiro com o emissor nativo in-place e executa dois increments + controle.
  Três contratos inválidos são rejeitados com -ENOTSUP antes de contexto/CS.
- Build NIR ganhou `-SessionClient`; build pipeline e Meson incluem a ponte.
  Runner de sessão ganhou `-Spirv`; mantém o caminho nativo anterior.
- Cliente NIR comparativo recusa explicitamente o modo GPU in-place, indicando
  o cliente de sessão: controle do alias preserva seed, não o sentinel do PUSH.
  Essa limitação é do comparador; a API não proíbe dispatch one-shot in-place.
- Testes host/XIR e nova auditoria `test_nir_persistent_evidence.py`.

Mesa 24.3.4 e seus libvtn/libnir/libcompiler/libmesa_util continuam reutilizados
sem modificações neste milestone. Frontend, canonicalização e dumps são Mesa;
seleção do subconjunto, XIR, emissor e recursos/submit SGPU são específicos Quasar.
Suporte continua escalar u32, local_size1x1x1, um load/add/store, set0/binding0,
stride4 e output16. Mov/copy e expressões constantes são normalizados pelo
caminho existente; isso não constitui um encoder mov genérico. Operações não
representáveis continuam rejeitadas, sem extrapolar encodings.

## Evidência de hardware

Cada linha representa três submits na mesma sessão, seqnos1/2/3:

| Seed | Primeiro dispatch | Segundo dispatch | Sem dispatch |
| --- | --- | --- | --- |
| 13579bdf | 13579be0 | 13579be1 | 13579be1 |
| 2468ace0 | 2468ace1 | 2468ace2 | 2468ace2 |
| ffffffff | 00000000 | 00000001 | 00000001 |

Nove submits persistentes: seis efeitos de memória, três controles. Regressão
adicional: quarenta submits dos perfis SSBO0/1023/1024/1025 e PUSH+66, comparando
NIR e referência legada em normal/diferente/wrap/controle. Total desta etapa:
49 submits, 36 efeitos e 13 controles. Todos CS/WAIT raw=0/errno=0, fence
completa, readback esperado e guards intactos. O legado não interpreta o novo
shader alias: este é comparado byte a byte com o emissor nativo já comprovado.

Contexto1, BO_LIST1, handles1/2/3/4. BOs65536/alignment4096. VA IB08000000,
output300080000, program100240000, descriptor100050000. IB1024 bytes,
start/size alignment32; IP1/instance0/ring1, chunkID1/length_dw8/flags0.
Fence seqno + WAIT_CS, sem syncobj. Deadline WAIT2s; timeout externo40s.
Run.log preserva chunks, handles/VAs, IB, raw/errno, estado/contexto e teardown.
Nenhum valor novo de ABI kernel foi necessário.

Consultas de contexto: fault_count/hangs/reset/flags zero. Nenhum sinal de
fault/reset no logcat coletado antes/depois. Dmesg negado, exit1 preservado em
todas as séries: não há visibilidade completa do kernel. Não ocorreu retry
automático ou reset provocado. Execuções novas entre 22:36 e 22:40 UTC.

## Verificações e proveniência

- 88/88 checks host, incluindo os 76 anteriores; os doze programas antigos
  exportados permanecem byte a byte iguais. Três exports novos alias/copy/fold
  iguais entre si. São quinze exports no total.
- Unit XIR: 18 positivos, 31 negativos, guards e destino intacto ao rejeitar.
- 174 auditorias de evidência passaram (170 anteriores + quatro novas).
- Cliente host de sessão também compilado/executado; não simula GPU.
- Código próprio compilado com -Wall -Wextra -Werror. Caches Mesa existentes
  reutilizados; flags ABI derivadas do compile_commands do build correspondente.
- `git diff --check` e checagem de whitespace dos arquivos novos/modificados.

Observado: equivalência de programa, acumulação GPU e lifetime independente.
Inferência sustentada: a ponte NIR preserva o perfil nativo já validado para
esses casos. Não há hipótese nova de ISA promovida a fato. Programa é gerado
independentemente pelo emissor C sem arquivos nativos como entrada; suas formas
opacas, descriptor e IB têm origem nas evidências/capturas históricas. Isso não
significa ISA inteiramente decodificada ou backend genérico sem legado.

## Artefatos

Pastas irmãs deste relatório, prefixo `2026-09-15-nir-persistent-`:
`host-01` (fontes shaders, SPIR-V, dumps, programas, results.json),
`normal-01`, `different-01`, `wrap-01`, `reg-ssbo0-01`, `reg-ssbo1023-01`,
`reg-ssbo1024-01`, `reg-ssbo1025-01`, `reg-push66-01`.
Cada execução GPU tem inputs.json, comandos em run.json, logs com hashes,
identidade, diagnóstico antes/depois. Evidências anteriores não sobrescritas.

Builds em quasar/, com snapshots/manifest:

- build-nir-persistent-host-20260915-01/sgpu-nir-client.exe:
  SHA256 3EC59D52540F558F580C0022835A2A330E3993AEA79EC3E8C698AC7D5A2B0EBB.
- build-nir-persistent-android-20260915-01/sgpu-nir-session-client:
  SHA256 1565816989E6AB222174EFF31D4F40BF3977FE0592D239F9C89080E40B9E44A8.
- build-nir-persistent-reg-20260915-01/sgpu-nir-client:
  SHA256 1DC5099838414B875991327EACCF6545E76A8BB5433BCA27F392568CB94633FA.
- build-nir-persistent-session-host-20260915-01/sgpu-nir-session-client.exe:
  SHA256 D63950CF259E01C0F8A4C88FBEA5E83440CE189A631C0B66BF61C835AFC4FD23.
- build-nir-persistent-xirunit-20260915-01/unit.log.

## Reprodução

PowerShell na raiz C:/Users/alvaro/Documents/radv, saídas novas obrigatórias:

```powershell
$python='C:/Users/alvaro/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
$mesa='archive/radv-xclipse940/deps-nir-20260907/build-android-repro'
./quasar/scripts/build-nir-client.ps1 -HostOnly -OutputDirectory quasar/build-nir-persist-repro-host-01
& $python quasar/tests/run_nir_host.py --client quasar/build-nir-persist-repro-host-01/sgpu-nir-client.exe --shader-tools C:/Users/alvaro/AppData/Local/Android/Sdk/ndk/27.0.12077973/shader-tools/windows-x86_64 --output data/devices/SM-S926B/nir-persist-repro-host-01 --ssbo --ssbo-index1 --ssbo-index2 --folding --algebraic --export-programs --wide-offsets --inplace
./quasar/scripts/build-nir-client.ps1 -SessionClient -MesaBuild $mesa -OutputDirectory quasar/build-nir-persist-repro-android-01
foreach($case in @(@('normal','0x13579bdf'),@('different','0x2468ace0'),@('wrap','0xffffffff'))) {
  ./quasar/scripts/test-session-device.ps1 -Serial RQCWC05E23D -Binary quasar/build-nir-persist-repro-android-01/sgpu-nir-session-client -Spirv data/devices/SM-S926B/nir-persist-repro-host-01/inplace.spv -Seed $case[1] -ReportDirectory "data/devices/SM-S926B/nir-persist-repro-$($case[0])-01" -RemoteDirectory "/data/local/tmp/quasar_nir_persist_repro_$($case[0])_01"
}
./quasar/scripts/build-nir-client.ps1 -MesaBuild $mesa -OutputDirectory quasar/build-nir-persist-repro-reg-01
foreach($shader in @('ssbo-read','offset-1023','offset-1024','offset-1025','add-66')) {
  $p=@{Serial='RQCWC05E23D'; Binary='quasar/build-nir-persist-repro-reg-01/sgpu-nir-client'; Spirv="data/devices/SM-S926B/nir-persist-repro-host-01/$shader.spv"; ReportDirectory="data/devices/SM-S926B/nir-persist-repro-reg-$shader-01"; RemoteDirectory="/data/local/tmp/quasar_nir_persist_repro_reg_${shader}_01"}
  if($shader -ne 'add-66') {$p.ReferenceSpirv='data/devices/SM-S926B/nir-persist-repro-host-01/add-1.spv'}
  ./quasar/scripts/test-nir-device.ps1 @p
}
& $python -m unittest discover -s quasar/tests -p '*evidence.py'
git diff --check
```

Auditorias conferem gravações identificadas, não substituem as novas execuções.
Inspecionar logcat/estado após cada série e parar em falha, sem retry de submit.

## Onde parou / próximo bloqueio

Integração NIR + sessão persistente concluída para o perfil exato alias/+1.
O próximo bloqueio de recursos é separar o BO de dados do programa fixo da
sessão: hoje o open cria todos os BOs internamente e não permite trocar um
pipeline compatível mantendo o mesmo buffer. Próximo experimento mínimo:
rebind explícito de programa compatível, apenas após fence concluída, sem
recriar/reinicializar output e sem inventar encoding. Ainda não implementado.
Não há recursos genéricos do chamador, multiqueue, dispatch assíncrono, graphics,
WSI, ACO ou compilador completo neste milestone.
