# Primeiro load SSBO controlado — referência Samsung, não backend próprio

## Confirmado

No S926B, shader `buffer[16] = buffer[0] + 1` executou com buffer[0]=13579bdf,
push=eca86420 propositalmente distinto, fence Vulkan concluída e readback
13579be0. Buffer[0] preservado e todas as demais palavras guard intactas:
`mismatches=0`, `vendor_shader=PASS independent_driver=0`.

O segundo experimento, em `../2026-09-08-ssboread-reference-02`, mudou somente
a operação +1 para +2, mantendo a entrada: saída13579be1, fence e guards
passaram. Um terceiro dispatch do mesmo binário/shader +2 com inputffffffff
e push0 produziu 1, confirmando wrap na referência (sem interposer nesse caso).

Isto NÃO declara suporte SSBO no emitter/NIR/backend próprio. É evidência
nova de hardware/compiler Samsung para fundamentar a próxima mudança.

## Código alterado e testes

`tests/reference.comp`: ramo opt-in SSBO_READ, sem alterar o ramo padrão.
`scripts/build-reference.ps1`: switch `-SsboRead`, exige -AddOne ou -AddTwo.
`tools/sgpu-vulkan-reference.c`: modo de compilação SGPU_REFERENCE_SSBO_READ
semeia words[0], passa push complementar e verifica preservação da entrada.
O modo anterior continua usando push normal e todo BO inicialmente sentinela.
Compilação NDK com -Wall -Wextra -Werror. Frontend NIR, lowering, emitter e
API SGPU não foram modificados. Capturador de ioctl existente foi reutilizado.

O controle desta referência é inspeção de memória antes de vkQueueSubmit;
não é um teste separado sem dispatch. Não atribuir a ele a cobertura negativa
completa do backend próprio. Consultas de faults/contexto pós-submit também
não são tão completas como em sgpu_submit_run. dmesg negado, preservado.

## Novo comportamento e valores observados

Programas capturados, 64KiB, filename em cada pasta capture:
`cs-001-map-009-h10-va100040000.bin`.

- +1 SHA256 36D09DFB2F5880479043246EDB8C1EF4D54D402862DDD3241F9795D3581D370F.
- +2 SHA256 A1ABAB8BD7954D6990628CA7367659F3BEF645BD61CA1A34BE6F9FFE91AD8EB1.
- Única diferença em todo o BO: offset0x28, DWORD4a000081 -> 4a000082.
- Hipótese restrita: esse campo acompanha o imediato aritmético nesta forma
  de shader. NÃO prova o opcode, registradores ou encoding genérico de iadd.
- O kernel SSBO muda várias palavras em relação ao kernel push. Não inferimos
  opcode de load apenas pela semelhança com ISA AMD.
- Metadata em0x140 continua 00040140,00100001,00000000,0003dfac.

O framing IB foi inspecionado offline com `tools/decode-reference.py`:
o stream Samsung usa SH[2e42]=00050000 (endereço baixo do BO descriptor
VA100050000) e SH[2e13]=6. O submit próprio atual usa descriptor em SH[2e43]
e SH[2e13]=8, com push em SH[2e42]. A nova captura não escreve SH[2e43].
Confirmados os valores; a correlação com a convenção de argumentos é inferência
apoiada pelos endereços e comparação, não especificação ISA universal.

Logs preservam context1, BO list0, quatro chunks (dois IBs, fence e lista
inline), IP1/ring1, IB VAs30002a000/300090000, sizes192/224, seqno1 e raw/errno.
Quatorze mapas BO capturados em cada execução. Esses não são os mesmos IBs
do submit independente e NÃO serão reproduzidos como stream completo.

## Reprodução e artefatos

Na raiz C:\Users\alvaro\Documents\radv:

```powershell
./radv-xclipse940/scripts/build-reference.ps1 -OutputDirectory radv-xclipse940/build-reference-ssbo-next -SsboRead -AddOne
# Ou -AddTwo para a segunda variante. Sempre novos diretórios/cache/capture.
```

Builds usados: `build-reference-ssboread-20260908-01` (+1) e
`build-reference-ssboread2-20260908-01` (+2), manifests/fontes/GLSL/SPIR-V ao lado.
Remotos respectivos `/data/local/tmp/radv_ssboread_20260908_01` e
`/data/local/tmp/radv_ssboread2_20260908_01`, ambos mantidos.
Os comandos exatos com timeout20s, SGPU_EXPECT_ADD_ONE/TWO, LD_PRELOAD e
SGPU_CAPTURE_DIR constam de `reference.json`; stdout/stderr em reference.log.
wrap.json registra a execução adicional. Cache exclusivo (`wbx`), captures
exclusivas e logs anteriores não foram sobrescritos.
Fence Vulkan timeout2s, sem timeout observado. Os dumps capturam programas
antes do submit, enquanto a prova de execução é fence + readback do cliente.

## Ponto de parada

Descobertos o primeiro programa controlado de leitura SSBO e as diferenças
de estado necessárias; ainda não integrados ao backend próprio. Próximo passo:
definir modo de recursos SSBO explícito na IR/API, preparar input no BO e
adaptar somente a convenção de argumentos observada, preservando o modo push.
Só então testar emitter restrito derivado dessas duas capturas com comparação
byte a byte, no-dispatch, guards e consultas de contexto/fault completas.
Não afirmar compilação ISA independente nem suportar novos campos por extrapolação.
