# 0019 — descriptor pool esgotado, fragmentação e cleanup

Base Mesa `26.3.0-devel` `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`
+ série 0001–0018. Aplicar `0019-descriptor-pool-exhaustion.patch` em seguida.

**PROVEN no SM-S926B:** pool sem espaço retorna `VK_ERROR_OUT_OF_POOL_MEMORY`,
handles são nulos na falha e o set pode ser realocado após liberação.
Fragmentação real ainda retorna `VK_ERROR_FRAGMENTED_POOL` no Quasar.
O 0018 falha em 32/32 tentativas de esgotamento; Samsung e 0019 passam.

O teste com o Wrapper e a camada BCn **instalados no Ludashi**, explicitamente
ativada pelo loader, crashava no 0018: alocação retornava fragmentação e a
camada usava um set nulo. Com 0019: quatro rodadas BC1/BC3 + RGBA8, 256 MiB
residentes adicionais, 40 readbacks corretos, guardas intactas.
Não é evidência de ativação implícita da camada dentro do jogo.

Também corrige a extensão lógica da arena (`util_vma_heap_init` recebe
tamanho, não endereço final) e desfaz o objeto CPU/reserva linear quando
a alocação do descriptor falha. Não houve medição de corrupção física por
esse limite nem quantificação de leak no jogo.

Regressão: 220/220 contra 0018, 210/220 contra Samsung, triângulo 3/3 por
driver, AHB 14/14, opaque/native-DMA sem erros. Replay 19/102 PASS.
Não altera ISA/PM4/cache, timeout, wave size, features, 0016/RMILAYOUT,
0017/p71e ou 0018/VA32. **Cuphead/GTA com 0019 NOT TESTED** nesta entrega;
artefato visual constante e timeout do jogo continuam OPEN.

[Logs, hashes, reprodução e limites](../../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).
