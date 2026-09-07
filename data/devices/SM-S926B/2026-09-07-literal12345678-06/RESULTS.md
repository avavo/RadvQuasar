# Template offline `0x12345678` → GPU — 2026-09-07

O programa `build/add305419896.bin` foi gerado pelo
`tools/sgpu-constant-template.py` a partir do template `add2.bin`. O manifest
do gerador em `2026-09-07-literal12345678-05/constructed/manifest.json` registra
que a saída tem SHA-256 `56BBA12D9356FE9CE074A180C4AC40E922FD1C563FDBB4515EF92CADA30DBD42`,
idêntico ao BO capturado no experimento `...-01`.

O probe recebeu esse arquivo por `SGPU_SHADER_BO`, sem `SGPU_EMIT_PROGRAM`, sem
SPIR-V e sem captura no processo. No S926B:

- `submit-generated.log`: `01020304 → 1336597C`, `CS/WAIT raw=0`, fence e
  `memory_effect_verified=1`;
- `wrap-generated.log`: `EDCBA988 → 00000000`, fence e uma palavra alterada;
- `no-dispatch-generated.log`: fence concluída, `CAFEDEAD`, zero alterações.

Todos os contextos tiveram `fault_count=0`, `fd_closed=1` e guardas intactas.
Isso confirma que o template offline reproduz o programa capturado e executa
independentemente do compilador Samsung naquele submit.

## Próximo bloqueio

A transformação agora cobre um literal observado de 32 bits, mas ainda depende
do programa-base e de offsets fixos; a generalização para outras operações,
recursos ou pipelines permanece bloqueada por ABI/ISA não determinado.
