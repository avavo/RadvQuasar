# Recurso256KiB e bit17 de B — 2026-09-14

## Resultado

BO de dados256KiB validado primeiro com input byte10000 já conhecido. Depois,
uma referência Samsung em20000 confirmou a mesma forma B; emissão própria20000
e predições20004/20008 sem captura passaram. **40 submits próprios**,30 efeitos
de uma palavra e10 controles, mais uma execução vendor. **76 checks host e155
auditorias passaram**, além dos testes C. NIR não foi ampliado.

Continuação de ../2026-09-14-ab128-lastword-01/RESULTS.md. O bit17 participa nos
pontos observados. Não foi descoberta largura total da ISA; bits18..31 e segunda
fronteira de formato continuam desconhecidos. Não se aceita intervalo arbitrário.

## Sequência e alterações

1. Admitido output_bytes262144 somente com ssbo_read+ssbo_rule. Programa,
   descriptor e IB continuam em BOs65536; toda infraestrutura de tamanho por BO
   já existente foi reutilizada. Descriptor DWORD2=40000. Baseline10000 passou
   em quatro casos antes da captura/acesso20000.
2. Referência Vulkan -SsboRead -AddOne -InputIndex32768 -DataBytes262144.
   Samsung executou com fence/readback13579be0 e zero mismatches. Uma captura,
   não uma série automática de offsets.
3. Depois da comparação dos bytes, API resource-aware admitiu apenas
   20000/20004/20008 adicionais, condicionados por bounds do recurso. CLI
   --run-rule-256k/--emit-rule-256k explícita. Cada novo ponto testado3,0,1,2:
   controle sem dispatch, normal, outro valor, wrap. Nenhum submit falhou.

src/sgpu_submit.c/include/sgpu_submit.h: tamanho256KiB permitido, sem mudança
de ABI kernel/IB. src/sgpu_program.c/include/sgpu_program.h: domínio explícito;
nenhuma alteração de opcode. tools/sgpu-ssbo-client.c: seleção do recurso/índices.
scripts/build-reference.ps1/tools/sgpu-vulkan-reference.c: recurso e input
controlados. Teste C bit17 e cinco auditorias novos. PUSH/NIR sem alterações.

## Captura e diferenças integrais

Slots0/1/2 do comparador: referênciafffc/64KiB,10000/128KiB,20000/256KiB.
Fontes/hashes em index*-manifest.json; diferenças em diff-*.json; IBs decodificados
em index*-ib.txt. Nova captura: ../2026-09-14-ab256-reference-01/capture,14 BOs.

De10000 para20000:

- Programa65536: apenas byte0x1e muda01→02, DWORD1c=00010000→00020000.
  Prefixo16 DWORDs de B, padding64 DWORDs, metadata0x140 e resto idênticos.
- Descriptor pool: apenas byte0xa muda02→04, DWORD2=20000→40000. Base300080000
  e último DWORD30014fac preservados.
- BO dados cresce131072→262144; semente passa10000→20000. Auditoria verifica
  integralmente65536 palavras capturadas, restante sentinelcafedead.
- BO013/handle14 muda VA3000a0000→3000c0000; payload completo131072 idêntico.
  Dois IBs192/224 bytes com payloads idênticos; primeiro30002a000 preservado,
  segundo relocado. Todos os outros BOs (exceto dados/programa/descriptor) iguais.

O comparador antigo por filename sinaliza BO013 como removido/adicionado;
ibs_equal=false inclui a VA diferente. Auditoria por map ordinal e payload
complementa isso sem descartar os arquivos brutos ou a extensão dos dados.

Generated32768 igual à captura inteira65536; SHA256
`8065E6EA11F0344C50D31382CBEB264A7F593A01F939BE5EA95735C572134875`.
Predições32769/32770 diferem somente no literal20004/20008. Emissão comparada
antes dos submits, sem carregar programa capturado no backend.

## Execuções, recursos e controle de falhas

| Pastas prefixo2026-09-14-ab256- | Próprios | Recurso |
| --- | --- | --- |
| baseline-01 |4|256KiB/input10000|
| index32768/index32769/index32770 |12|256KiB|
| reg0/reg1/reg2 |12|64KiB/caminho antigo|
| reg128-lastword |4|128KiB/input1fffc|
| push66 |8|64KiB/NIR e parser antigo|

SSBO readbacks13579be0,2468ace1,00000000,cafedead no controle. Push66:
13579c21,2468ad22,00000041,cafedead. Guards0, input preservado, changed_words1
com dispatch e0 sem dispatch. Dados256 possuem guard_scan_words65536.

Own context1, handles1/2/3/4, BO_LIST1/4 entradas prioridade0; dados300080000,
IB08000000, programme100240000, descriptor100050000. Programme/descriptor/IB
BOs65536; IB1024 bytes, alinhamentosIB32; IP1 instance0 ring1, um chunkID1
length_dw8, flags0, seqno1/WAIT_CS, semsyncobj. Descriptor
00080000,00000003,00040000,30014fac. Input20000=3000a0000, saída300080040,
fim exclusivo dados3000c0000. IB próprio idêntico ao baseline128 por caso.
WAIT monotônico+2s, timeout externo10s (push40s; referência20s/Vulkan fence2s).

Todos CS/WAIT próprios raw0 errno0, WAIT status0, fence completa; estados antes/
depois hangs/reset/flags/state2_flags/fault_count0. Logs de cada caso contêm VA,
handles/chunks/IB inteiro/descriptor/fixup/seqno/readback/teardown. Jsons guardam
comando, serial, UTC, raw exit e hash; binary-sha256 confere com build manifest.

Logcat all-buffers acessível sem indicação de GPU fault/reset nos dados revisados.
Matches amplos classificados em logcat-review.json: MediaPlayer resetDrmState
(DRM de mídia), HYPER-HAL GPU_MINLOCK TIMEOUT e comando adb da referência ecoado.
dmesg negado/exit1 preservado; não afirmamos ausência de eventos inacessíveis.
Sem retries de submit, sem apagar evidências. S926B RQCWC05E23D/S926BXXSHDZH3.

## Regra, proveniência e limites

Escolha experimental A seX<1000 (DWORD1c=e0500000 OR X), B nos offsets aceitos
>=1000 (DWORD1c=X no prefixo16). Perfil uint32 alinhado4, sameBO, output64,
+1; +2 somenteoffset0. API64:0..65532 excetoalias64. Recursos128/256 admitem
também10000/10004/10008/1fffc;256 adiciona exatamente20000/20004/20008.
3fffc/40000, vizinhos não enumerados, tamanhos desconhecidos continuam recusados.

**Observado:** resultados, bytes e recursos acima. **Inferência:** não há
truncamento simples a17 bits de deslocamento nesse perfil, pois offsets20000,
20004 e20008 leem a semente alta;0/4/8 permanecemcafedead. Nenhuma terceira
forma foi necessária no bit17 isolado e nas duas composições testadas.
**Não provado:** largura total, intervalo inteiro, semântica de cada instrução,
ou interpretação interna byte-offset versus índiceDWORD<<2 em loads alinhados.

Templates/palavras opacas/IB são capture-derived; programas são gerados por
regra C sem arquivos nativos como entrada.20004/20008 não possuem captura.
Não se afirma ISA clean-room completa nem compatibilidade AMD/Adreno.

## Testes e reprodução

Builds preservados: build-ab256-client-20260914-01 (baseline antes dos offsets),
-02 (final), build-ab256-reference-20260914-01, build-ab256-nir-host-20260914-01
e build-ab256-nir-android-20260914-01, sob radv-xclipse940. Manifests/snapshots e
flags -Wall -Wextra -Werror. Análise estática do submit e git diff --check passaram.

Host76/76 em ../2026-09-14-ab256-nir-host-01. NIR32768 chega ao frontend0 e
rejeita lowering-129/processo1 antes de GPU: nir-reject.log/json. Não houve NIR
para offsets novos. Testes C antigos:16383 offsets offline e formas exatas;
resource18 positivos/15 negativos; bit17 novo3 positivos/9 negativos. Rejeições
não alteram destino.155 auditorias (150 anteriores+5) em audits.log.
CLI rejeita32771/65536/recurso128 sem gerar arquivo ou ioctl; +2 retornaencoder-22.

Comandos, a partir de C:/Users/alvaro/Documents/radv, usando saídas NOVAS:

```powershell
./radv-xclipse940/scripts/build-submit-client.ps1 -SsboEncoding -OutputDirectory radv-xclipse940/build-ab256-repro-client-01
./radv-xclipse940/scripts/build-reference.ps1 -SsboRead -AddOne -InputIndex 32768 -DataBytes 262144 -OutputDirectory radv-xclipse940/build-ab256-repro-reference-01
./radv-xclipse940/scripts/build-nir-client.ps1 -HostOnly -OutputDirectory radv-xclipse940/build-ab256-repro-host-01
./radv-xclipse940/scripts/build-nir-client.ps1 -MesaBuild radv-xclipse940/deps-nir-20260907/build-android-repro -OutputDirectory radv-xclipse940/build-ab256-repro-android-01
```

Após push/chmod: `timeout 10 REMOTE/sgpu-ssbo-client --run-rule-256k 1 CASE INDEX`,
CASE3,0,1,2, primeiroINDEX16384, depois32768/32769/32770. Capturar antes/depois e
parar na primeira falha. Comandos exatos executados estão em case-N.json/emit.json/
reference.json e push66/run.json. Regressões64 --run;128 --run-rule-128k.

Host: run_nir_host.py --ssbo --ssbo-index1 --ssbo-index2 --folding --algebraic
--export-programs --wide-offsets, cliente novo, NDK shader-tools e saída nova.
Auditorias: python -m unittest discover -s radv-xclipse940/tests -p '*evidence.py'.
C: Zig cc -target x86_64-windows-gnu -std=c11 -Wall -Wextra -Werror -O2,
-I radv-xclipse940/include, src/sgpu_program.c mais test_ssbo_program/rule/resource/
bit17.c individualmente. Executáveis preservados no client-02.

## Onde parou

Bit17 confirmado, recurso256KiB validado, NIR ainda fechado. Próximo ponto
informativo sem captura:3fffc, para combinar bits16/17 com baixos dentro deste
recurso. Ainda não executado neste relatório. Bit18 exigiria recurso maior e
baseline isolado, nunca acesso40000 no BO256KiB. Não declarar largura17/18/32.
