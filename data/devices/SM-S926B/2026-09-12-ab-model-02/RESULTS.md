# A/B model 02 — fronteiras, relocação e domínio explícito

## Conclusão

Podemos responder operacionalmente, **no perfil experimental atual**:
para um offset constante X em bytes, alinhado4, dentro de0..65532 e diferente
de64 (saída), o encoder escolhe A se X<0x1000 e B caso contrário; materializa X
nos locais abaixo. Essa regra reproduz capturas e fez predições corretas no S926B.

Não equivale a provar toda a ISA ou executar cada offset do intervalo. A escolha
do limiar reproduz a política observada em1023/1024; não prova que outras formas
seriam rejeitadas pela GPU. **Limite total de B permanece desconhecido.** Não
houve segunda fronteira observada nos pontos testados até0xfffc. Opt-in mantido;
NIR não ampliado. O trabalho encerra este ciclo com a evidência faltante
claramente delimitada, não com declaração de largura inventada.

## 1. Hipótese inicial e evidência reconstruída

Base: ab-review-01, index1025-review-01, ten-steps-01, stride-review-01 e capturas
históricas1023/1024/1025/1026/16383. Classes: A=hardware observado; B=offline;
C=correlação; D=hipótese não provada (distintas dos nomes das formas nativas).

Forma A: prefixo14 DWORDs; offset incorporado ao DWORD0x1c.
Forma B: prefixo16 DWORDs, sequência7e0002ff/literal, espera preservada,
e0500000/80400000; aritmética/store deslocados8 bytes; padding64 DWORDs.
Metadata em0x140 permanece.1023→1024 muda36 bytes/12 DWORDs no programa;
1024→1025 muda só byte0x1c, literal1000→1004;1026=1008;16383=fffc.
Descriptor/IB/VA idênticos nas referências, exceto dados semeados e programa.

Stride4 words[4] e stride16 slots[1].value geraram os mesmos14 BOs para leitura
física byte16 e saída64. Portanto o índice lógico sozinho não determina o campo;
o layout é normalizado pelo compilador. Byte displacement e índice de DWORD
deslocado2 continuam equivalentes para os loads32 alinhados deste perfil.

## 2. Casos discriminativos, uma única captura nova

- Predições2047/2048: offsets1ffc/2000, carry de potência intermediária ainda
  não testado como par. Sem capturas Samsung para esses shaders.
- Predição8191: offset7ffc, aproxima fronteira alta. Sem captura.
- Referência8192: offset8000, bit15 isolado. Verifica forma e não apenas readback;
  confronta possibilidade de tratamento especial/sinal ou segunda seleção.
- Relocação8192: muda SOMENTE base do BO de dados/saída e descriptor associado,
  preservando índice, tipo, programa, programaVA, metadata, IB e addend. Teste
  ortogonal para quantidade absoluta versus contribuição relativa ao recurso.

Não recapturamos0ffc/1000/1004/fffc: já há evidência direta.4004 e8004 também
tinham predições executadas; não seria informativo repetir todas as potências.

## 3. Nova captura e bytes

../2026-09-12-ab02-reference-01 contém14 BOs, log integral e JSON comando/hash.
Samsung8192+1 passou fence/readback13579be0, zero mismatches. Comparado a1024,
apenas byte0x1d do programa muda10→80 (DWORD0x1c=00008000). Comparado a16383,
somente o mesmo DWORD muda8000→fffc. Nenhuma mudança de forma, metadata,
descriptor ou IB. O outro BO alterado é dados, movendo a semente. Todos os
offsets/bytes e hashes em diff-*.json e index*-manifest.json; slots0/1/2 aqui
significam1024/8192/16383.

generated-8192.bin emitido pelo cliente próprio coincide integralmente com
captura64KiB, SHA256:
F4CD901FFF92ACE8B7C3DAD27B9ABD0194E1290ECBFD4B3F6ED219BB4CD61A32.
Captura não é entrada do emitter. Templates são capture-derived; os programas
preditos são gerados pela regra sem arquivos nativos Samsung.

## 4. Resultados GPU e regressões solicitadas

| Série | Casos | Resultado |
| --- | --- | --- |
| pred2047 / pred2048 / pred8191 |4 cada|uint32, wrap, guards e controles passaram|
| anchor8192 |4|programa igual à referência, todos passaram|
| relocated8192 |4|base nova, programa e IB preservados, todos passaram|
| reg0 / reg1 / reg2 |4 cada|SSBO antigo normal/diferente/wrap/control passou|
| push66 |8|NIR e parser antigo, quatro casos cada, passaram|

Totais:40 submits próprios,30 com um efeito de palavra e10 controles sem efeito;
uma execução vendor adicional. +1:13579bdf→13579be0,2468ace0→2468ace1,
ffffffff→00000000; no-dispatch deixa cafedead. Push+66:13579c21,2468ad22,
00000041 e cafedead no controle.

CS/WAIT raw0 errno0, fence completa, zero bad_guards. Context antes/depois com
hangs/reset/flags/fault_count zero. Logcat acessível sem indicação de fault/reset;
matches amplos eram power-hint HYPER-HAL TIMEOUT e comandos adb ecoados.
dmesg permanece negado, exit1 preservado. Nenhum submit falhou ou foi repetido
automaticamente. Não interpretamos ioctl0 sozinho como execução.

Parâmetros por submit:context1; handles1/2/3/4,list1; IB08000000,1024 bytes,
min alignment32; program100240000, descriptor100050000; IP1 instance0 ring1;
chunkID1 length_dw8;seqno1/WAIT_CS,sem syncobj; WAIT2s,timeout10s (push40s).
Logs contêm IB DWORDs, endereços, pointers, caches, raw errors, guards e estados.

## 5. Relocação: quantidade relativa, não VA absoluta independente

Base original300080000 →400180000. Input offset8000: endereço efetivo esperado
300088000→400188000; output+40:300080040→400180040. Descriptor original
00080000,00000003,00010000,30014fac passa a
00180000,00000004,00010000,30014fac. Código gerado tem o mesmo literal8000.
IBs são byte a byte iguais nos logs; programaVA e metadata fixup também iguais.
Submit verifica prefixo e toda região fora de metadata sem alterações.

**A:** resultados corretos em ambas as bases, com guards/controles.
**C:** literal contribui para deslocamento relativo a uma base transportada pelo
recurso. Hipótese de literal como VA absoluta independente da base foi contrariada.
**D:** semântica exata de cada instrução/registro continua desconhecida; não
atribuímos automaticamente a operação a uma instrução AMD documentada.

## 6. Regra e domínio

**A:** X<1000, DWORD0x1c=e0500000 OR X, prefixo14 DWORDs.
**B:** X>=1000, DWORD0x1c=X no prefixo alternativo16 DWORDs;7e0002ff,
e0500000 e80400000 preservados. Restante do programa/metadata preservado.
Não há segunda fronteira observada em2000/8000 ou nos pontos altos anteriores.

Domínio implementado: uint32 alinhado4, input/output no mesmo BO64KiB, output64,
descriptor/layout fixos, +1; +2 só em input0; alias64/OOB/desalinhamento rejeitados.
Bits2..15 participaram de casos observados. Bits0/1 não exercitados por alinhamento;
bits16..31 não exercitados pelo tamanho do recurso. Não declaramos largura16/32.
O intervalo é uma regra experimental sustentada por amostragem, não prova GPU
exaustiva. NIR mantém exclusivamente a lista antiga de offsets comprovados.

Hipóteses contrariadas neste conjunto: truncamentoB a12bits; casoB exclusivo a
1024/1025; literalB absoluto independente da base; índiceGLSL sozinho ignorando
layout; necessidade de outra forma nos pontos testados2000/8000. Não eliminadas:
segunda fronteira acima do recurso; máscara/largura exata; outras codificações
legais; formatos/subword/unaligned; composição arbitrária com outras ALUs.

## 7. Implementação, host e NIR

Nenhuma mudança de encoding foi necessária: a regra anterior predisse os novos
resultados. Adicionado somente --run-rule-relocated ao cliente, usando bases já
permitidas pela API; selector de referência8192; testes offline/evidence novos.
PUSH não alterado. Opt-in ssbo_rule mantido. Não houve ampliação de NIR/IR.

Teste C agora nomeia10 fronteiras:ffc,1000,1004,1ffc,2000,3ffc,4000,7ffc,8000,fffc,
além de16.383 offsets emitidos offline e rejeições sem mutação. Isso valida a
implementação, não executa16.383 casos em hardware. **76/76 checks NIR host,
141/141 auditorias** passaram (138 anteriores preservadas). Build NDK cliente e
NIR, análise estática do cliente, host C: -Wall -Wextra -Werror. diff check passou.

Mesa revisado novamente: nir_lower_io.c:2433 descreve nir_lower_explicit_io com
strides/offsets explícitos e suporte a cadeias com casts. É o candidato adaptável
para deref→recurso+byte-offset, desde que raiz de resource_index/descriptor e
address_format sejam coerentes. nir_deref_instr_get_const_offset em nir_deref.c:311
recalcula layout por size_align; não é substituto direto para layout explícito
arbitrário. Nenhum desses helpers define os bits A/B. Preparação de integração:
preservar set/binding, extrair offset constante em IR, manter whitelist e checar
scalar32/alinhamento/bounds antes da regra. Integração não foi habilitada sem testes.

## 8. Reprodução e evidência

Raiz C:/Users/alvaro/Documents/radv. Todos os caminhos de saída devem ser novos.
Captura em ab02-reference-01; execuções em ab02-pred2047/pred2048/pred8191,
ab02-anchor8192/relocated8192/reg0/reg1/reg2/push66. Cada JSON registra comando
exato, UTC, serial, exit e hash. Build manifests snapshotam fontes/flags.
Aqui ficam comparação integral, generated-*.bin, exports, rule-host.log e audits.log.

```powershell
./radv-xclipse940/scripts/build-reference.ps1 -OutputDirectory radv-xclipse940/build-ab02-reference-20260912-01 -SsboRead -AddOne -InputIndex 8192
./radv-xclipse940/scripts/build-submit-client.ps1 -SsboEncoding -OutputDirectory radv-xclipse940/build-ab02-client-20260912-01
./radv-xclipse940/scripts/build-nir-client.ps1 -MesaBuild radv-xclipse940/deps-nir-20260907/build-android-repro -OutputDirectory radv-xclipse940/build-ab02-nir-android-20260912-01
```

Depois do push, comandos diretos seguem
`timeout 10 /data/local/tmp/radv_ab02_client_20260912_01/sgpu-ssbo-client --run-rule 1 CASE INDEX`.
CASE0..3, INDEX2047/2048/8191/8192. Para relocação usar --run-rule-relocated,
mesmoINDEX8192; regressões --run comINDEX0/1/2. Push usa test-nir-device.ps1
com add-66.spv de ab-nir-host-01 e o novo build; inputs.json/run.json preservam
todos os argumentos. run_nir_host.py foi reexecutado com flags --ssbo
--ssbo-index1 --ssbo-index2 --folding --algebraic --export-programs --wide-offsets,
cliente build-ab-nir-host-20260912-01, saída nova ab02-nir-host-01.

## 9. Evidência faltante e próximo experimento mais informativo

Não faltam mais repetições aleatórias dentro de64KiB para decidir a implementação
operacional deste perfil. Falta **separar limitação do recurso da largura da formaB**.
Próximo: suportar BO de dados128KiB (sem aumentar programa/IB), manter input8000
e programa idêntico e validar mudança de tamanho/descriptor isoladamente. Só após
esse baseline, capturar input10000 e comparar comfffc; então predizer10004.
Isso exercita bit16 sem OOB e pode separar literal16bits de campo maior/terceira
forma. Não foi executado neste ciclo; tamanho/descriptor ainda não validados.

Logo o modelo está fechado como regra operacional experimental no domínio
documentado, mas o modelo completo da ISA não. Essa lacuna concreta justifica
manter opt-in, bounds rígidos e NIR fechado, em vez de anunciar limite falso.
