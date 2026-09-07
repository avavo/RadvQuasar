# Captura Samsung: literal `0x12345678` — 2026-09-07

## Hipótese e captura

O experimento anterior tinha evidência somente para `+1`, `+2`, `+64`, `+65`
e `+66`. A referência Vulkan Samsung foi compilada com
`SGPU_EXPECT_ADD_LITERAL=305419896`, executada no Xclipse 940 com o capturador
de ioctl já usado, e escreveu `0x258BF257` para entrada `0x13579BDF`.
`CS_SUBMIT`/fence/readback do próprio programa Samsung passaram (`mismatches=0`).

O programa nativo é
`capture/capture/cs-001-map-009-h10-va100040000.bin`, 64 KiB, SHA-256
`56BBA12D9356FE9CE074A180C4AC40E922FD1C563FDBB4515EF92CADA30DBD42`.
Comparado ao `add66.bin` anterior (SHA-256
`832D8FD3B91F5AD04EAF8E33C325019EE099D3373A08F17083EB6819B46DF4F3`), há
exatamente quatro bytes diferentes em `+0x10`: `42 00 00 00` →
`78 56 34 12`, ou DWORD `0x00000042` → `0x12345678`. O restante é idêntico.

## ABI observado

O log preserva device Samsung `vendor=0x144d`, id `0x02600200`, queue compute,
quatorze BO mappings capturados, quatro chunks no submit Vulkan, `seqno=1`,
`vkWaitForFences result=0` e readback esperado. O objetivo desta captura é o
programa/constante; ela não substitui o submit próprio com consultas extras de
contexto/fault, que foi feito nos relatórios seguintes.

## Limites

Confirmado: para este template, o literal de 32 bits ocupa o DWORD completo em
`+0x10`; não é seguro deduzir ISA AMD ou que todas as instruções usem o mesmo
formato. A primeira tentativa de construção offline falhou porque o gerador
antigo ainda deslocava o sufixo somente para `65/66`; o diagnóstico está
preservado em `compare.py` e foi corrigido isoladamente.

Próximos testes separados: emissor/API e frontend SPIR-V com o literal capturado.
