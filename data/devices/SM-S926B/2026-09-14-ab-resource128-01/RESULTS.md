# Recurso 128 KiB e bit16 da forma B — 2026-09-14

## Resultado e ponto de retomada

**A forma B funciona além de 0xffff.** BO de dados 128 KiB validado primeiro
com o offset já comprovado 0x8000, depois com 0x10000 e as predições sem captura
0x10004/0x10008. Os quatro casos de cada ponto passaram no backend próprio:
normal, outro valor, wrap uint32 e no-dispatch. NIR não foi ampliado.

36 submits próprios: 27 com efeito de uma palavra e 9 controles sem efeito.
Uma execução Samsung adicional, usada apenas como referência. 76/76 checks
NIR host, uma rejeição NIR extra em16384 e 147/147 auditorias passaram.
Builds com -Wall -Wextra -Werror; análise estática do submit; testes C antigos
e novo recurso passaram. Não apagamos nem sobrescrevemos evidências anteriores.

**Não é prova de largura17/32 nem de ISA completa.** O bit16 participa nos
casos observados; bits17..31 e eventual segunda fronteira continuam desconhecidos.
0x1fffc agora é o maior endereço seguro deste recurso, NÃO um limite de B e
NÃO foi liberado/testado pelo novo perfil. O encoder128 permite somente os três
novos pontos acima do domínio64 antigo.

## Hipótese e sequência experimental

Retomada exata: ../2026-09-12-ab-model-02/RESULTS.md. A/B, stride equivalente e
relocação já estavam investigados. Faltava separar bounds do recurso de largura
do deslocamento; repetir offsets baixos não distinguiria as hipóteses restantes.

1. Somente recurso: ampliar dados para131072, com programa/descriptor/IB BOs
   ainda65536 e programa B literal8000 inalterado. GEM_CREATE, mmap, VA_MAP,
   inicialização, guards e teardown usam tamanho próprio de cada BO; descriptor
   DWORD2=20000. Quatro casos aprovados antes de qualquer acesso acima deffff.
2. Uma captura Samsung: in[16384]+1, buffer/range131072. Compilador Vulkan
   oficial executou, fence completa, readback13579be0 e zero mismatches.
3. Comparação integral, emissão própria da âncora e predição16385/16386 sem
   capturar esses shaders. Quatro casos por ponto; regressões0/1/2 e push66.

Não alteramos várias camadas para corrigir uma falha: nenhum submit falhou.
A extensão do encoding só foi ativada depois do baseline de recurso e da captura.

## Diferenças de bytes e recursos

Comparações slots0/1/2 nesta pasta: captura8192 anterior, captura16383 anterior,
nova captura16384. Fontes listadas em index*-manifest.json, hashes e todos os
DWORDs divergentes em diff-*.json; decodificação dos IBs em index*-ib.txt.

- Programa inteiro65536: fffc→10000 altera somente DWORD em0x1c, bytes1c/1d/1e
  (`fc ff 00 00`→`00 00 01 00`). De8000→10000 mudam bytes1d/1e.
- Sequência16 DWORDs de B, padding64 DWORDs, metadata0x140 e todo o resto
  permanecem iguais. Nenhuma terceira forma observada ao atravessarffff.
- Descriptor pool262144: só DWORD2 em0x8 muda10000→20000 (um byte, offset0xa).
  DWORD0/1 mantêm base300080000; DWORD3 mantém30014fac.
- Dados:65536→131072, semente transferida defffc para10000, resto cafedead
  antes de CS. Auditoria verifica integralmente as32768 palavras da captura.
- Map013/handle14 (BO do segundo IB) muda VA300090000→3000a0000; seu payload
  completo131072 é idêntico. Os dois IBs têm payloads idênticos192/224 bytes;
  o primeiro continua30002a000. Não se afirmou igualdade dos endereços/chunks.
- Todos os outros BOs, associados por map ordinal, têm payloads idênticos.

O comparador histórico por filename sinaliza o BO013 como ausente/adicionado,
pois sua VA mudou, e compara somente a região comum de BOs com tamanhos distintos.
A auditoria nova faz a comparação complementar por map, incluindo BO de dados
inteiro e BO013 relocado. Esses detalhes não foram descartados/normalizados fora
da evidência bruta. `ibs_equal=false` no resumo inclui a diferença real de VA.

Programa gerado16384 igual à captura inteira, SHA256:
`002D4038F3BC562714438DF311A76F5CE39EF9FE9D1C2FE5E24019940C549CF9`.
Generated16385/16386 diferem dele somente no literal, respectivamente10004/10008.

## Regra e interpretação da evidência

No perfil escalar uint32, output byte64, mesmo BO, +1:

- A: X<1000; DWORD1c=e0500000 OR X, prefixo14 DWORDs.
- B: X>=1000 nos pontos/domínio aceitos; DWORD1c=X após7e0002ff, prefixo16
  DWORDs; e0500000/80400000 e demais palavras permanecem preservados.
- API64 antiga: alinhado4,0..65532 exceto64; +2 somente em0, como antes.
- API resource-aware: mesmo domínio com tamanho65536/131072; para131072,
  acrescenta exclusivamente10000/10004/10008. Recusa1000c,1fffc,20000,
  desalinhamento, alias64, tamanho desconhecido e +2 fora de0.

**Observado:** fence/readback/guards, bytes acima, BO maior, equivalência completa
da emissão à âncora. Nos três novos pontos, os endereços baixos0/4/8 continuam
sentinel e a semente só existe no offset alto. Resultado esperado não coincide
com cafedead+1. Portanto truncamento simples do deslocamento a16 bits neste
perfil é refutado; também não houve necessidade de terceira forma em10000.

**Inferência:** DWORD2 acompanha tamanho do recurso em bytes nesse descriptor;
isto não prova regras gerais de bounds/OOB nem que essa seja sua única semântica.
O bit16 do literal contribui para selecionar a entrada no recurso. Evidência
anterior de relocação sustenta contribuição relativa à base, não VA absoluta
independente. Byte displacement e índiceDWORD<<2 continuam equivalentes sob
alinhamento4; o experimento não distingue a interpretação interna da ISA.

**Proveniência:** estrutura de programa/IB e palavras opacas são capture-derived;
os programas novos são materializados pelo encoder C, sem abrir/importar arquivos
nativos Samsung. As predições10004/10008 não possuem captura de referência.
Isto é geração por regra sobre formas observadas, não um compilador ISA clean-room
com instruções todas decodificadas. Não copiamos ISA Adreno nem inferimos GFX por IDs.

## Resultados GPU e ABI registrada

| Pasta (prefixo2026-09-14-ab128-) | Execuções | Recurso | Resultado |
| --- | --- | --- | --- |
| baseline-01 |4|128 KiB, input8192|todos passaram|
| index16384 |4|128 KiB, âncora|todos passaram|
| index16385 / index16386 |8|128 KiB, sem captura|todos passaram|
| reg0 / reg1 / reg2 |12|64 KiB, caminho antigo|todos passaram|
| push66 |8|64 KiB, NIR e parser antigo|todos passaram|
| reference-01 |1 Samsung|128 KiB|fence/readback/guards passaram|

SSBO:13579bdf→13579be0;2468ace0→2468ace1;ffffffff→00000000; controlecafedead.
Push+66:13579c21,2468ad22,00000041,cafedead. Cada teste com dispatch tem
changed_words1 e bad_guards0; controle tem0/0. Inputs não alterados.

Backend próprio: context1, handles1/2/3/4, BO_LIST1,4 entradas prioridade0;
IB VA08000000,1024 bytes, alinhamentos mínimos IB32, flags0;
outputVA300080000, programVA100240000, descriptorVA100050000;
IP1 instance0 ring1, um chunkID1 length_dw8, seqno1/WAIT_CS, sem syncobj;
WAIT absoluto monotônico+2s, timeout externo10s (push40s). Dados128KiB mapeados
até3000a0000 exclusivo; input16384=300090000 e output=300080040.
Prefixo/IB próprio não mudaram entre baseline histórico e novos offsets.

CS/WAIT raw0 errno0 e WAIT status0 em todos os próprios; estado antes/depois
hangs/reset/flags/state2_flags/fault_count0. Logs registram handles, VA, chunks,
IB inteiro, fixups, caches, readbacks e liberação. Novo guard_scan_bytes explicita
o tamanho verificado. Jsons preservam comando, serial, UTC, exitCode e hash.

Dispositivo RQCWC05E23D, SM-S926B, S926BXXSHDZH3, kernel6.1.157-android14-11.
Logcat acessível sem evidência de GPU fault/reset; matches amplos revisados eram
HYPER-HAL SF_GPU_MINLOCK TIMEOUT (já antes dos testes) e comando adb ecoado.
dmesg permanece Permission denied/exit1, preservado antes/depois. Isto NÃO é
garantia sobre logs kernel inacessíveis. Não houve retry automático de submit.

## Código e validação host

`sgpu_submit.h/.c`: output_bytes0/65536 mantém default;131072 exige SSBO rule;
tamanho individual em todas as alocações/mapas/guards/unmaps, inclusive retirement
pendente. Checa bounds antes de multiplicar índice; programa comparado ao emitter
antes de abrir DRM. Extensão de struct é source API: recompilar callers.

`sgpu_program.h/.c`: sgpu_program_emit_ssbo_add_resource separa tamanho do recurso
do programme buffer; wrapper64 e whitelist legacy preservados. `sgpu-ssbo-client.c`:
--run-rule-128k/--emit-rule-128k explícitos. `build-reference.ps1` e referência C:
DataBytes restrito, limites de input, descriptor range e guards coerentes.

`test_ssbo_resource.c`:8 positivos,12 negativos, igualdade do domínio antigo,
buffer intacto em rejeições e guarda após programa. `test_ssbo_rule.c` preservado:
16383 offsets emitidos offline,10 fronteiras nomeadas; não são16383 testes GPU.
`test_ssbo_program.c` preservado. `test_ab_resource128_evidence.py`:6 auditorias
novas, total147; verificam GPU, tamanho, hashes de logs/binários, predições, todos
os BOs capturados, IBs e negaçõesdmesg. NIR host novo76/76.

Mesa/NIR/lowering não alterados. Teste extra com reference.spv16384 chega ao NIR
(frontend_rc0), mas lowering rejeita com -129, processoexit1, gpu_opened0;
log integral e raw return em nir-bit16-rejected.log/json. Não foi anunciado
SPIR-V→NIR→GPU para os três novos offsets. Push66 percorreu NIR e parser antigo
na GPU; equivalência do caminho SSBO antigo segue coberta pelos testes host/GPU.

## Reprodução (usar sempre nomes de saída novos)

Raiz C:/Users/alvaro/Documents/radv. Builds preservados:
build-ab128-client-20260914-01 (baseline anterior à extensão de offsets),
build-ab128-client-20260914-02 (final), build-ab128-reference-20260914-01,
build-ab128-nir-android-20260914-01 e build-ab128-nir-host-20260914-01.
Manifests contêm flags, fontes/snapshots e SHA256. binary-sha256.log/json associa
os binários remotos aos builds. Os JSONs case-N/reference/emit/run guardam os
comandos efetivamente executados, sem carregar capturas no cliente próprio.

```powershell
./radv-xclipse940/scripts/build-submit-client.ps1 -SsboEncoding -OutputDirectory radv-xclipse940/build-ab128-repro-client-01
./radv-xclipse940/scripts/build-reference.ps1 -SsboRead -AddOne -InputIndex 16384 -DataBytes 131072 -OutputDirectory radv-xclipse940/build-ab128-repro-reference-01
./radv-xclipse940/scripts/build-nir-client.ps1 -HostOnly -OutputDirectory radv-xclipse940/build-ab128-repro-host-01
./radv-xclipse940/scripts/build-nir-client.ps1 -MesaBuild radv-xclipse940/deps-nir-20260907/build-android-repro -OutputDirectory radv-xclipse940/build-ab128-repro-android-01
```

Depois de push/chmod em diretório remoto NOVO, executar via capture-adb.ps1:
`timeout 10 REMOTE/sgpu-ssbo-client --run-rule-128k 1 CASE INDEX`, CASE0..3,
INDEX8192 primeiro, depois16384/16385/16386; interromper se qualquer caso falhar.
--emit-rule-128k 1 NEW.bin INDEX exporta exclusivamente; não sobrescreve.
Regressão64: `--run 1 CASE INDEX`, INDEX0/1/2. Push66: test-nir-device.ps1,
mesmos parâmetros em ../2026-09-14-ab128-push66/inputs.json e run.json.
Coletar identidade, logcat/dmesg antes/depois; preservar retornos não zero.

```powershell
$py='C:/Users/alvaro/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
& $py -m unittest discover -s radv-xclipse940/tests -p '*evidence.py'
& $py radv-xclipse940/tests/run_nir_host.py --ssbo --ssbo-index1 --ssbo-index2 --folding --algebraic --export-programs --wide-offsets --client radv-xclipse940/build-ab128-repro-host-01/sgpu-nir-client.exe --shader-tools C:/Users/alvaro/AppData/Local/Android/Sdk/ndk/27.0.12077973/shader-tools/windows-x86_64 --output data/devices/SM-S926B/2026-09-14-ab128-repro-host-01
$zig='./radv-xclipse940/deps-nir-20260907/zig-python/ziglang/zig.exe'
foreach($test in @('test_ssbo_program','test_ssbo_rule','test_ssbo_resource')) {
  & $zig cc -target x86_64-windows-gnu -std=c11 -Wall -Wextra -Werror -O2 -I radv-xclipse940/include radv-xclipse940/src/sgpu_program.c "radv-xclipse940/tests/$test.c" -o "radv-xclipse940/build-ab128-repro-client-01/$test.exe"
  if($LASTEXITCODE){throw 'build failed'}
  & "./radv-xclipse940/build-ab128-repro-client-01/$test.exe"
  if($LASTEXITCODE){throw 'test failed'}
}
git diff --check
```

## Próximo bloqueio real

Fechado neste ciclo: separar o antigo teto64KiB do bit16 de B; regra prediz a
travessiaffff sem nova forma. Não falta outra captura de10004/10008: já existem
predições independentes com efeito observado. O próximo bit discriminativo é17,
que exigiria recurso256KiB e baseline de tamanho antes de input20000. Alternativa
mais conservadora: predizer1fffc no recurso128KiB já validado, sem nova captura,
para confrontar a combinação dos bits baixos com bit16. Isso ainda não provaria
bit17 nem largura total; manter limites e opt-in explícitos.

O port parou com recurso128KiB/âncora10000/predições10004/10008 comprovados e
regressões preservadas. Não habilitado NIR arbitrário, graphics, WSI ou nova ISA.
