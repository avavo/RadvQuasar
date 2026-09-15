# B em0x1fffc — último uint32 do recurso128KiB

## Confirmado nesta sessão

Predição **in[32767]+1**, byte offset0x1fffc, executada no SM-S926B sem nova
captura Samsung. Quatro submits próprios passaram: controle sem dispatch
primeiro, depois normal, outro valor e wrap. Fence completa, CS/WAIT raw0 errno0,
readback correto, input preservado e nenhuma alteração indevida no BO.

Este é um resultado adicional ao relatório ../2026-09-14-ab-resource128-01/RESULTS.md,
não uma recontagem de suas36 execuções. Nenhum resultado antigo foi sobrescrito.

## Hipótese testada e mudança mínima

O recurso128KiB e a forma B em10000/10004/10008 já estavam comprovados. Faltava
testar a combinação do bit16 com os bits baixos, em vez de apenas bit16 isolado.
Mantivemos tamanhos, VA, descriptor, IB, metadata e +1; alteramos somente o
literal previsto para1fffc. Não usamos in[32768]: seria OOB no recurso atual.

O encoder resource-aware passou a permitir **somente mais esse ponto**. Modo
--run-rule-128k aceita índice32767, mas não libera o intervalo16387..32766.
API64 continua rejeitando1fffc; +2 em32767,1fff8,1fffd e20000 continuam recusados.
NIR não foi alterado. Não há mudança nas instruções opacas ou na montagem do IB.

Programa gerado65536 bytes: comparado ao generated16384 anterior, somente bytes
0x1c/0x1d mudam; DWORD em0x1c passa00010000→0001fffc. Toda região restante,
incluindo padding/metadata, é idêntica. Comparação feita antes do primeiro submit.
SHA256 do generated.bin:
`7FCE0380B7A3050147620478B0FB35B946458F3E155CDAFCD00DCE97A5AABEDE`.

**Proveniência:** programa gerado por regra em C, sem arquivo nativo como entrada;
prefixo/IB/palavras opacas continuam derivados das capturas históricas. Nenhuma
captura de shader32767 foi feita. Não é declaração de ISA decodificada completa.

## Resultados e evidência bruta

| Caso | Input | Readback | Palavras alteradas | Fence / guards |
| --- | --- | --- | --- | --- |
|0|13579bdf|13579be0|1|PASS / 0 falhas|
|1|2468ace0|2468ace1|1|PASS / 0 falhas|
|2|ffffffff|00000000|1|PASS / 0 falhas|
|3, sem dispatch|13579bdf|cafedead|0|PASS / 0 falhas|

Ordem real3,0,1,2; cada chamada tem fd/VM/context novo. Guards abrangem32768
palavras do BO, exceto a alteração esperada na saída; input final permanece
intacto. Não há guarda além da alocação e não afirmamos teste de acesso OOB.

context1; handles1/2/3/4; BO_LIST1 com4 entradas prioridade0. Dados em300080000,
131072 bytes; IB BO08000000, programa100240000, descriptor100050000, todos65536.
Input efetivo esperado30009fffc, output300080040; descriptor
00080000,00000003,00020000,30014fac. IP1 instance0 ring1, alinhamentosIB32,
IB1024 bytes, chunkID1 length_dw8, um chunk, flags0. Seqno1/WAIT_CS, semsyncobj.
WAIT monotônico absoluto+2s, timeout externo10s. IBs completos iguais aos da
âncora16384 em cada caso. Fixup de metadata do programa continua o já validado.

CS/WAIT raw0 errno0, WAIT status0; context antes/depois hangs/reset/flags/
state2_flags/fault_count0. Liberação normal sem retirement pendente. Logcat
all-buffers antes/depois sem matches GPU fault/reset/hang/timeout na inspeção.
dmesg retorna Permission denied/exit1, preservado; não inferimos ausência de
eventos em logs inacessíveis. Nenhum submit falhou nem precisou de retry.

Identidade: RQCWC05E23D, SM-S926B, firmwareS926BXXSHDZH3. identity.log/json,
case-{0,1,2,3}.log/json, emit.log/json, binary-sha256.log/json e logs de sistema
nesta pasta. Jsons guardam comandos, temposUTC, exitCode e SHA256. Binário remoto
confere com build-ab128-lastword-20260914-01/build-manifest.json.

## Rejeições e regressões

- CLI: vizinho32766, OOB32768 e32767 em modo64 retornam2 sem alocação/CS;
  +2 em32767 retorna1, encoder_rc=-22. Nenhum arquivo de saída criado.
- NIR: shader32767 compilado para SPIR-V por glslc, validado por spirv-val;
  chega ao NIR (frontend_rc0), lowering rejeita -129, processo1, gpu_opened0.
  lastword.spv/spvasm e nir-reject.log/json preservados. Não executamos esse
  offset via NIR e não usamos compilador Samsung para a predição própria.
- Novo build host ligado ao Mesa existente: **76/76 checks**, incluindo
  equivalência/rejeições do caminho antigo. Saída em
  ../2026-09-14-ab128-lastword-host-01. Teste NIR32767 é adicional aos76.
- Testes C antigos mantidos: formas exatas e16383 offsets do domínio64
  emitidos offline. Teste resource agora9 positivos/15 negativos, com
  destino intacto em rejeições e guarda depois do programa.
- **150/150 auditorias** passaram,147 anteriores e3 novas; logs, hashes,
  bytes, IBs, readbacks, fences e rejeições verificados por
  test_ab_lastword_evidence.py. Não são150 novos submits GPU.
- Build Android/host -Wall -Wextra -Werror, análise estática do cliente
  e git diff --check passaram. Regressão GPU0/1/2/push66 da sessão anterior
  permanece preservada; não foi reexecutada nesta etapa de um único offset.

## Reprodução

Raiz C:/Users/alvaro/Documents/radv. Usar diretórios de saída/remotos NOVOS.
Código alterado: sgpu_program.c/.h (ponto explícito), sgpu-ssbo-client.c
(CLI), test_ssbo_resource.c; teste de evidência novo separado. Submit API,
tamanho do recurso e frontend/lowering NIR não mudaram nesta etapa.

```powershell
./radv-xclipse940/scripts/build-submit-client.ps1 -SsboEncoding -OutputDirectory radv-xclipse940/build-lastword-repro-01
./radv-xclipse940/scripts/build-nir-client.ps1 -HostOnly -OutputDirectory radv-xclipse940/build-lastword-nir-repro-01
```

Depois de push/chmod, usar capture-adb.ps1 para preservar cada retorno:
`timeout 10 REMOTE/sgpu-ssbo-client --run-rule-128k 1 CASE 32767`, CASE3,0,1,2,
parando na primeira falha. Emissão: `--emit-rule-128k 1 NEW.bin 32767`.
Os comandos concretos usados constam dos JSONs desta pasta.

Host C: Zig cc -target x86_64-windows-gnu -std=c11 -Wall -Wextra -Werror -O2,
-I radv-xclipse940/include, src/sgpu_program.c e tests/test_ssbo_{program,rule,resource}.c.
Executáveis preservados no build-lastword acima (nome real
build-ab128-lastword-20260914-01). Logs test_ssbo_*.log nesta pasta.
NIR host: mesmo run_nir_host.py do relatório anterior, com flags --ssbo
--ssbo-index1 --ssbo-index2 --folding --algebraic --export-programs --wide-offsets,
binário build-ab128-lastword-nir-20260914-01/sgpu-nir-client.exe e saída nova.
Auditoria: python -m unittest discover -s radv-xclipse940/tests -p '*evidence.py'.

## Conclusão e próximo bloqueio

**Observado:** B em1fffc executa usando a mesma forma e só o literal previsto,
sem alterar recurso/descriptor/IB. A combinação de bits2..16 funciona nesse
ponto; não houve mudança de forma nos pontos testados até1fffc.
**Não provado:** intervalo128KiB inteiro, largura total, bits17..31, todas as
formas legais de encoding ou semântica exata das instruções. Nem1fffc é tetoISA.

O próximo experimento discriminativo é **bit17**. Requer primeiro BO de dados
256KiB, mantendo programa e offset10000 comprovados para isolar tamanho/
descriptor; somente após esse baseline, referência controlada de offset20000.
Não executar20000 no BO128KiB. O trabalho parou aqui, com opt-in e NIR fechado.
