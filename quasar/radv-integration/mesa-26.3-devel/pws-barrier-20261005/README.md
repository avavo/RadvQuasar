# 0027 — handshake PWS de flush CB/DB

Aplicar sobre 0001–0026; entra no geom5. No 940, seleciona o handshake PWS
observado no Samsung em vez do fence em memória seguido de WAIT_REG_MEM.
Não remove as barreiras nem aumenta timeout. `RADV_XCLIPSE_PWS=0` é controle,
não configuração geral de jogos.
[Captura, arquivos, testes e limites](../../../../data/devices/SM-S926B/2026-10-05-rdr2-pws-0027-24/RESULTS.md).

Sondas/regressão passaram; o RDR2 geom5 ainda travou. O addon completo
`diag-rdr2-pws1.patch` se aplica separadamente sobre a produção 0001–0027,
com recorder/marcadores; não faz parte do ICD de produção.
