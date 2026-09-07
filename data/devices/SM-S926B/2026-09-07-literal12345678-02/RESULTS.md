# Emissor C: literal `0x12345678` — 2026-09-07

O emissor `sgpu_program_emit_add()` foi ampliado somente para a forma observada
na captura Samsung: constantes `>=65` usam `0x8000ff02` seguido de um DWORD
literal completo. `1`, `2` e `64` continuam nas formas compactas; valores entre
3 e 63 que não foram capturados continuam rejeitados.

Build NDK do probe: `build-shader-literal12345678-20260907-01`; SHA-256 do
binário `8AA0A7F5ECF7C2D363673ACBB98ECA3895C1C0DB852DB70F32743DD72C11FFC7`.
No S926B, sem arquivo de programa e sem captura, o emissor produziu e o backend
submeteu:

| log | entrada | readback | fence/efeito |
| --- | --- | --- | --- |
| submit | `13579BDF` | `258BF257` | `CS/WAIT raw=0`, 1 palavra, 0 guardas |
| wrap | `EDCBA988` | `00000000` | `CS/WAIT raw=0`, 1 palavra, 0 guardas |
| no-dispatch | `13579BDF` | `CAFEDEAD` | fence, zero mudanças |

Todos retornaram zero; contexto antes/depois sem hangs/reset, `fault_count=0`,
`fd_closed=1`. Os logs preservam BO handles, VAs, lista, IB completo, IP/ring,
timeout e retornos brutos. `program_source=emitted` e
`capture_file_opened=0` registram a proveniência.

## Parada

O campo literal passou do caso capturado para execução independente. A forma
`>=65` é uma extensão ainda dependente do template; não é compilador geral.
