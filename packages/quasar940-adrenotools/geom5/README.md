# v0.2.5-geom5 — barreiras como o driver da Samsung (0027)

`AMD_RADV_Quasar_v0.2.5_geom5.zip` contém só `meta.json` e `vulkan.quasar.so`
(ICD **geom4 + 0027**), o formato que o launcher instala.

## O que muda

Com o geom4, o RDR2 ainda travava ao entrar no gameplay (`ERR_GFX_STATE`). No momento do
travamento a GPU está no mesmo estado do hang do GTA SA corrigido pelo 0023: nenhum shader
rodando e o processador de comandos esperando um valor em memória que nunca chega. Esse valor
vem da forma como o RADV espera os flushes de cor/profundidade. O driver da Samsung nunca usa
essa forma: ele usa o mecanismo de espera interno do GFX11 (PWS). O geom5 passa a fazer igual.
**No jogo:** o RDR2 ainda trava no mesmo ponto; o diagnóstico rdr2-pws1 localiza onde o CP para.

[Patch e evidência](../../../quasar/radv-integration/mesa-26.3-devel/pws-barrier-20261005/README.md).

## Validação (S926B)

| Teste | geom4 | geom5 |
| --- | --- | --- |
| cópia + barreira + draw, 60 s | PASS | PASS, ~10% mais rápido |
| geometria (10 casos) | PASS | PASS |
| P7.2 | 9/9 | 9/9 |
| Nível 1 | 220/220 | 220/220 |

ICD `vulkan.quasar.so`: sha256 `877f44212c1b932b…`. Sem recorder de diagnóstico.
ZIP: sha256 `c509809849a6526e42caad6800f506b2c56bb9309e3ef71841c09114e5ed7c17`.

## Para voltar

Selecionar o geom4. Para comparar no mesmo driver, `RADV_XCLIPSE_PWS=0` nas variáveis de
ambiente do container volta às barreiras antigas.
