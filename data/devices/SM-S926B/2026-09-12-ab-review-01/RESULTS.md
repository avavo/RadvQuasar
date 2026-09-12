# Modelo operacional A/B: duas capturas e validação preditiva

## Resultado e limites

Implementada uma regra A/B **experimental, opt-in, para o perfil atual**, depois
de duas novas capturas estratégicas e validada em pontos sem captura. Não é uma
especificação geral da ISA nem uma prova de todos os endereços do intervalo.

Entrada da regra: **byte_offset**, não índice GLSL nem stride. Perfil: load uint32,
mesmo BO64KiB, outputbyte64, +1; +2 permanece permitido somente no inputbyte0.
Aceita offset alinhado4 em0..65532, exceto64 (alias da saída deliberadamente fora
do perfil). Rejeita desalinhamento, overflow/OOB e combinações não comprovadas.

| Forma | Regra operacional implementada |
| --- | --- |
| A, byte_offset <0x1000 | template A, DWORD0x1c = e0500000 OR byte_offset |
| B, byte_offset >=0x1000 | template B, DWORD0x1c = byte_offset; sequência7e0002ff, literal, bf89fc07, e0500000,80400000 preservada |

Escolher0x1000 como transição reproduz o compilador observado em1023/1024/1025.
Não prova que a GPU rejeite outra forma nesse limiar. Não foi testado e0501000.
**Limite superior real da forma B NÃO foi encontrado:** ela funciona até0xfffc
no perfil atual.65532 é limite seguro deste recurso, não limite da ISA. Não houve
acesso OOB para tentar descobrir encoding. Bits superiores do literal permanecem
sem evidência e a API os rejeita.

## Por que só duas novas capturas

1. Index1026 (offset1008) separa continuação da forma B de caso especial de1024/1025.
2. Index16383 (offsetfffc) exercita todos os bits2..15 no maior load32 inteiramente
   contido no BO atual. É mais informativo que outro ponto adjacente e não muda
   tamanho de descriptor, VA, output, tipo de load ou addend.

Ambas passaram pela referência Samsung com fence/readback. Comparação de14 BOs
contra1025: somente literal DWORD0x1c e localização da semente de dados mudam.
Programa restante, metadata, descriptor completo e dois IBs são idênticos.
diff-*.json e manifestos guardam todos os bytes/deltas/hashes. Slots0/1/2 do
comparador aqui significam1025/1026/16383. Essas duas capturas distinguem modelos
úteis neste domínio; não existe alegação de mínimo matemático universal.

## Hipóteses confrontadas

| Hipótese | Evidência/interpretação |
| --- | --- |
| B é especial só para1024/1025 | Contrariada por capturas1026/16383 e novos pontos GPU |
| Literal B acompanha byte offset dentro do BO | Fortemente sustentada:1000,1004,1008,fffc e predições intermediárias passaram |
| B trunca a12 bits | Contrariada por efeitos nos offsets superiores mantendo input0 sentinel |
| A/B são a mesma palavra com máscara maior | Não descreve o código produzido: B acrescenta sequência e muda operando; outra codificação GPU não foi excluída |
| Índice lógico GLSL é o operando nativo | Contrariada como regra direta pelo teste stride4/16: índices4/1 produzem código e estado iguais para byte16 |
| Byte offset versus índice de DWORD deslocado2 | Continuam equivalentes para loads32 alinhados; não atribuir unidade física definitiva |
| Campo B tem16 ou32 bits utilizáveis | Não separado; só bits até15 foram exercitados no perfil atual |

Referência anterior1023/1024/1025: A tem e0500ffc; B tem7e0002ff +1000/1004,
e0500000 e80400000. Metadata e IBs iguais. Já separam forma compacta de alternativa
nesse conjunto, sem nomes de opcodes/registradores copiados de AMD ou Adreno.

## Validação preditiva sem novas capturas

Após implementar a fórmula, gerados diretamente os programas para os índices:
3,65,1022 (A);1027,4097,8193,16382 (B). **Nenhum desses sete programas foi obtido
de captura Samsung.** Os dois novos pontos capturados1026/16383 também foram
emitidos e comparados integralmente antes do submit.

Nove índices × quatro casos =36 submits próprios, todos passaram:
13579bdf→13579be0;2468ace0→2468ace1;ffffffff→00000000; controle sem dispatch
preservacafedead.27 efeitos de uma palavra e nove controles sem efeito; fences
completas, guards intactos, CS/WAIT raw0 errno0. Regressão adicional pelo caminho
normal index0+2 retornou13579be1 com fence/readback. Não houve falha de submit.

Isso é evidência preditiva da regra no perfil, mais forte que só reproduzir
capturas. **Não significa que16.383 offsets tenham sido executados na GPU.**
Foram exercitados nove novos índices nesta matriz, além da evidência histórica.

## Alterações de código e separação de responsabilidades

- sgpu_program_emit_ssbo_add_offset recebe bytes, valida perfil e escolhe A/B.
  Substitui cadeia de casos de emissão por duas regras. Templates de opcode/
  registradores permanecem capture-derived; não se inventou um compilador ISA.
- sgpu_program_emit_ssbo_add_index mantém a antiga lista de índices autorizados,
  converte index*4 APENAS para seu contrato scalar32 e chama a regra. Regressões
  e rejeições públicas antigas preservadas.
- sgpu_submit_request.ssbo_rule é opt-in explícito; valida índice antes de
  multiplicar e compara programa integral com a regra. Rejeita flag sem SSBO.
  Sem opt-in, mantém o contrato anterior. BO/fence/cache/guard continuam reutilizados.
- sgpu-ssbo-client --run-rule/--emit-rule distingue experimento de modo normal;
  parsing decimal limita índice16383. Registra flag e offset em bytes.
- NIR não foi ampliado para intervalos; lista existente permanece. Regra de bytes
  não conhece layout GLSL. Próxima integração deve consumir endereço normalizado
  no Xclipse IR, via infraestrutura Mesa, não duplicar semântica de SPIR-V.

Mesa já fornece folding, deref stride e explicit-IO; nada disso determina os
bits nativos de A/B. Não adicionamos helpers genéricos duplicados. Por enquanto
a distinção byte_offset/index reside na fronteira explícita do emitter; ainda
falta migrar a IR de índices fixos para recurso+offset com validação equivalente.

## Testes e diagnóstico

Teste C de domínio:16.383 offsets alinhados não-alias emitidos offline, verificação
de formato/metadata/trailing guard e rejeição sem mutação. É teste da implementação
da regra, não prova semântica de ISA. Testes C antigos também passam.
76/76 checks NIR host com binário recompilado e138/138 auditorias passaram;
135 auditorias anteriores preservadas. Build NDK e análise estática do cliente
passaram; host C/NIR compilados com -Wall -Wextra -Werror. git diff --check passou.

Todos os submits têm registros completos: contexto1, handles1/2/3/4, list1;
IB08000000/tamanho1024/alinhamento32, output300080000, program100240000,
descriptor100050000, IP1 instance0 ring1, chunkID1 length_dw8, seqno1/WAIT_CS,
sem syncobj, WAIT2s e timeout10s. Before/after flags/hangs/reset/faults zero.
Logcat disponível sem indicação de fault/reset; matches amplos foram HYPER-HAL
power-hint TIMEOUT. dmesg negado/exit1 preservado: visibilidade kernel limitada.

## Artefatos e reprodução

Raiz C:/Users/alvaro/Documents/radv. Usar caminhos novos em cada repetição.
Capturas: ../2026-09-12-ab{1026,16383}-reference-01 (14 BOs cada).
Execução: ../2026-09-12-ab-ruleINDEX-gpu-01, para os nove índices acima, contendo
generated.bin, emit.json/log, case0..3 JSON/log, logcat e dmesg. Comandos exatos,
UTC, serial, raw exits e SHA256 preservados em JSON. Builds snapshotam fontes.

```powershell
./radv-xclipse940/scripts/build-reference.ps1 -OutputDirectory radv-xclipse940/build-ab1026-reference-20260912-01 -SsboRead -AddOne -InputIndex 1026
./radv-xclipse940/scripts/build-reference.ps1 -OutputDirectory radv-xclipse940/build-ab16383-reference-20260912-01 -SsboRead -AddOne -InputIndex 16383
./radv-xclipse940/scripts/build-submit-client.ps1 -SsboEncoding -OutputDirectory radv-xclipse940/build-ab-rule-20260912-01
```

Push do cliente para diretório remoto novo, então:
`timeout 10 /data/local/tmp/radv_ab_rule_20260912_01/sgpu-ssbo-client --run-rule 1 CASE INDEX`.
CASE0..3; não repetir automaticamente uma falha. Capturar contexto/logs antes/depois
como nos arquivos existentes. Emitir para nome novo com --emit-rule para auditar
os bytes, sem substituir generated.bin histórico.

Comparação offline:

```powershell
& C:/Users/alvaro/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe radv-xclipse940/tools/review-ssbo-addressing.py --folders 2026-09-12-index1025-reference-01 2026-09-12-ab1026-reference-01 2026-09-12-ab16383-reference-01 --output data/devices/SM-S926B/NOVO-AB-REVIEW
```

## Onde paramos

Modelo operacional A/B implementado e amostrado em hardware no BO64KiB;
limite superior real de B continua aberto. Para testá-lo além deffff, primeiro
validar recurso maior/descriptor correspondente com programa baseline, só depois
capturar offsets de fronteira. Isso adiciona uma variável de recursos e não pode
ser confundido com simples extensão da máscara. Alternativa mais próxima da
pipeline: normalizar NIR em recurso+byte-offset mantendo este perfil opt-in.
Não avançamos a RADV/graphics/WSI nem habilitamos addressing genérico no NIR.
