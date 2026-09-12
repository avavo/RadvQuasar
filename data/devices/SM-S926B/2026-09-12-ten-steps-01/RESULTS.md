# Dez passos concluídos: mudança de forma em SSBO offset0x1000

## Sequência executada

1. Fechada a evidência stride4/stride16: ../2026-09-12-stride-review-01/RESULTS.md.
   Os14 BOs são idênticos para words[4] e slots[1].value; inputbyte16/outputbyte64.
2. Conferidos harness/UAPI/layout:1023/1024 significam0xffc/0x1000, ambos dentro
   do BO64KiB, sem mudar load32, output16, addend1, descriptor ou VA. Mesa já
   representa stride explícito; nenhum cálculo novo de layout foi inventado.
3. Construída referência1023 com NDK -Wall -Wextra -Werror e SPIR-V validado.
4. Capturada/executada1023: fence e readback13579be0, zero mismatches.
5. Construída referência1024, mudando apenas índice/posição da semente CPU.
6. Capturada/executada1024: fence/readback corretos, sem retry.
7. Comparados todos14 BOs e dois IBs; encontrada mudança de forma no programa.
8. Emitter recebeu somente as duas formas EXATAS capturadas, não regra de intervalo.
9. Gerados arquivos no dispositivo; hash e bytes iguais às capturas; oito submits
   próprios passaram com wrap/guards/controles. Regressão index0+2 também passou.
10. Reexecutados testes, preservados artefatos/erros, documentada a interpretação
    e atualizado o estado. Nenhum resultado histórico foi sobrescrito.

## Descoberta principal

**B, offline:**1023 usa e0500ffc em0x1c.1024 NÃO usa e0501000. O programa passa
de14 para16 DWORDs antes do padding, com a seguinte sequência observada:

```text
offset   index1023       index1024
0x18     bf89fc07        7e0002ff
0x1c     e0500ffc        00001000
0x20     80000000        bf89fc07
0x24     bf8903f7        e0500000
0x28     4a000081        80400000
0x2c     e0684040        bf8903f7
0x30     80000000        4a000081
0x34     bfb00000        e0684040
0x38     bf9f0000        80000000
0x3c     bf9f0000        bfb00000
```

Padding64 DWORDs passa a terminar em0x13c, em vez de0x134. Metadata0x140..0x14f
continua idêntica; nenhum outro byte do programa muda. A comparação integral
1023→1024 encontra36 bytes/12 DWORDs alterados no programa, incluindo os dois
novos DWORDs de padding0x138/0x13c. Só mais um BO difere: a semente muda de0xffc
para0x1000 em dados. Descritor completo, outros12 BOs, todos VAs e ambos IBs
permanecem idênticos. (Dos14 BOs, programa e dados diferem; os12 restantes não.)

**A, hardware:**ambas as sequências capturadas são executáveis também pelo
backend próprio, sem capturas como entrada do cliente. **C, forte correlação:**
o compilador troca uma forma de deslocamento imediato por outra que materializa
0x1000 e muda o operando80000000→80400000. **D, não provado:**nome da instrução
7e0002ff, registrador envolvido, máscara exata, limite físico do hardware ou regra
genérica para outros offsets. A escolha do compilador não prova que e0501000
seja inválido em hardware; tal palavra NÃO foi executada.

A hipótese de continuar interpolando o mesmo template foi contrariada pela saída
real do compilador. Um campo imediato de12bits é agora uma hipótese plausível
para essa escolha, não uma especificação comprovada. Não copiar ISA AMD/Adreno.

## Implementação delimitada

O frontend NIR não mudou: ainda admite índices0/1/2, não1023/1024 nem layouts
arbitrários. O emitter/client direto admite os pontos capturados0/1/2/4/63/64/1023/1024
(+2 só em0).1024 tem sequência estática própria;1023 tem palavra observada no
template antigo. A API de submit reutiliza validação integral, seed, cache,
guards e fence. Nenhuma generalização de bits, descriptors, registro ou ABI.

Os programas emitidos têm65536 bytes e SHA256:

-1023: F5B8D2BA772C7953B8DD8B36E2FEF43964424FE8102EC6459E47C8D4F01C077E
-1024: FE6274086C09D5037032FD0EDE5E4024B5DA9DFAB70F5EAD13593A040550DD0B

Os arquivos foram comparados com as capturas ANTES do submit. Emitter gera bytes
sem carregar Samsung; a origem dos encodings continua sendo a captura Samsung.

## Validação

Para cada índice, input13579bdf→13579be0;2468ace0→2468ace1;ffffffff→00000000;
controle sem dispatch preserva cafedead. Seis efeitos de uma palavra, dois
controles sem efeito, todos com guards intactos e fence. CS/WAIT raw0 errno0.
Regressão adicional index0+2 retorna13579be1 com fence/guards. Context state
antes/depois mantém hangs/reset/flags/faults zero em todos os casos verificados.

Parâmetros completos estão nos logs: contexto1, handles1/2/3/4, list1, IBVA08000000
tamanho1024/alinhamento mínimo32, output300080000, program100240000,
descriptor100050000, IP1 instance0 ring1, chunkID1 length_dw8, seqno1/WAIT_CS,
sem syncobj. WAIT2s, timeout externo10s; vendor20s. Dados/input no mesmo BO.
Logcat coletado não indica fault/reset; matches amplos eram power-hint TIMEOUT
e comandos adb ecoados. dmesg permanece negado (exit1 preservado), limitando
visibilidade. Não houve falha de submit nem tentativa com encoding hipotético.

61/61 checks host com cliente NIR recompilado;132/132 auditorias (129 anteriores
preservadas); teste C de fronteiras com todos os casos antigos e novos passou.
1022/1025 e1023/1024+2 permanecem rejeitados sem tocar buffer. Builds NDK/host
com -Wall -Wextra -Werror, static analysis do submit e git diff --check passaram.
Auditorias leem evidência histórica, não substituem os submits novos acima.

## Artefatos e reprodução

Raiz: C:/Users/alvaro/Documents/radv. Usar nomes novos em todas as repetições.
Referências: ../2026-09-12-index{1023,1024}-reference-01, com14 snapshots cada.
Encoder: ../2026-09-12-index{1023,1024}-encoder-01, generated.bin, case0..3,
emit.json, logcat/dmesg. Metadados JSON preservam comandos exatos, UTC, serial,
exit e SHA256 dos logs. Builds snapshotam fontes e flags.
Neste diretório, slots0/1/2 do comparador significam índices64/1023/1024.

```powershell
./radv-xclipse940/scripts/build-reference.ps1 -OutputDirectory radv-xclipse940/build-index1023-reference-20260912-01 -SsboRead -AddOne -InputIndex 1023
./radv-xclipse940/scripts/build-reference.ps1 -OutputDirectory radv-xclipse940/build-index1024-reference-20260912-01 -SsboRead -AddOne -InputIndex 1024
./radv-xclipse940/scripts/build-submit-client.ps1 -SsboEncoding -OutputDirectory radv-xclipse940/build-boundary12-encoder-20260912-01
```

Depois de push para diretório remoto novo, comandos diretos seguem:
`timeout 10 /data/local/tmp/radv_boundary12_encoder_20260912_01/sgpu-ssbo-client --run 1 CASE INDEX`.
CASE0..3, INDEX1023/1024. Capturas vendor usam reference.json dos respectivos
diretórios; não reutilizar seus cache/output paths. Comparador:

```powershell
& C:/Users/alvaro/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe radv-xclipse940/tools/review-ssbo-addressing.py --folders 2026-09-09-index64-reference-01 2026-09-12-index1023-reference-01 2026-09-12-index1024-reference-01 --output data/devices/SM-S926B/NOVO-REVIEW
```

## Próximo bloqueio

Separar a forma alternativa de1024 de uma regra geral: capture1025+1 e compare
integralmente antes de concluir que só o literal muda. Isso testa se a nova forma
acompanha0x1004, sem mudar base/addend/layout. Depois testar offset não adjacente
e composição+2. O passo seguinte NÃO deve ser uma máscara0xfff automática nem
copiar convenções de registradores de outro driver. Os dez passos terminam aqui.
