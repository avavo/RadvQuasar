# Manifesto dos ~30 binários de teste da sessão anterior recuperada

Binários em `/data/local/tmp/quasar-p6-triangle-20260920-01/` no S926B,
hash e timestamp de build capturados em 2026-09-22 à noite, antes de
qualquer limpeza. `icd-wgp.so` (`aa03cdbf...`) é confirmado, por hash, o
mesmo binário "experimental" já documentado em
[`2026-09-22-p62-graphics-capture-01/RESULTS.md`](../../../../data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/RESULTS.md)
(§0k do graphics-evidence.md) — cross-validação de que a reconstrução da
timeline abaixo está correta.

Todos os binários: `first_triangle=FAIL` em todo teste. Nenhum promove a PASS.

## Ordem de build (timestamp Unix, ordem cronológica real — não alfabética)

| # | Timestamp | Binário | SHA-256 | Lote 1 `fs_invocations` | Lote 2 `fs_invocations` |
| --- | --- | --- | ---: | ---: | ---: |
| 1 | 1790116541 | `icd-breakbatch.so` | `b647bb8e93c7…` | 0 | 0 |
| 2 | 1790117500 | `icd-stock-binner.so` | `ade2a6e4ea61…` | 312 | 0 |
| 3 | 1790117785 | `icd-center-binner.so` | `be1e7030061f…` | 312 | 0 |
| 4 | 1790117871 | `icd-bypass.so` | `c845e4d2ae4f…` | 312 | 0 |
| 5 | 1790117917 | `icd-killor.so` | `65dd194f4763…` | 312 | 0 |
| 6 | 1790117983 | `icd-vrs.so` | `75566850b746…` | 312 | 0 |
| 7 | 1790118046 | `icd-aa.so` | `6a36b94f51b0…` | 0 | 0 |
| 8 | 1790118149 | `icd-ngg64.so` | `0643fa399a19…` | 312 | 0 |
| 9 | 1790118182 | `icd-pc0.so` | `5be9e762e3e6…` | 312 | 0 |
| 10 | 1790118244 | `icd-winscissor.so` | `3799a7261ea6…` | 0 | 0 |
| 11 | 1790118505 | `icd-primfilter0.so` | `23c8cb75e0d5…` | 312 | 0 |
| 12 | 1790118748 | `icd-mode2.so` | `1085bc3a8299…` | 312 | 0 |
| 13 | 1790118808 | `icd-nggmode100.so` | `14da734d738e…` | 312 | 0 |
| 14 | 1790118866 | `icd-screen0.so` | `72d33428f3ef…` | 312 | 0 |
| 15 | 1790119082 | `icd-multprim.so` | `59d5d0005835…` | 312 | 0 |
| 16 | 1790119213 | `icd-dbshader810.so` | `99e2ed267856…` | 312 | 0 |
| 17 | 1790119259 | `icd-baryc.so` | `90db97023a8d…` | 0 | 0 |
| 18 | 1790119416 | `icd-psinput2.so` | `39b6b6d13614…` | 312 | 0 |
| 19 | 1790119541 | `icd-lowva.so` | `bf4e619e22ae…` | 312 | 0 |
| 20 | 1790119732 | `icd-cbflush.so` | `970fd438f3f8…` | 312 | 0 |
| 21 | 1790119895 | `icd-smallprim41.so` | `978255b6371c…` | 312 | 312 |
| 22 | 1790120326 | `icd-rx.so` | `9b46430bce51…` | 312 | 0 |
| 23 | 1790120395 | `icd-rx4k.so` | `66d241cc0245…` | 312 | 0 |
| 24 | 1790120505 | `icd-rx4k2.so` | `a5b7712e5ecb…` | 312 | 0 |
| 25 | 1790120601 | `icd-rxmeta.so` | `66cbc594f77a…` | 312 | 0 |
| 26 | 1790120946 | `icd-wave32.so` | `39dba03ed4c8…` | crash/timeout | (não repetido) |
| 27 | 1790121050 | `icd-pass.so` | `9b1b4d1c5e64…` | 0 (nome era meta, não resultado) | (não repetido) |
| 28 | 1790121177 | `icd-sub64.so` | `2f3b3e97c1a2…` | 312 | 0 |
| 29 | 1790121244 | `icd-stageexact.so` | `71a309c43376…` | 312 | 312 |
| 30 | 1790121326 | `icd-pscu.so` | `cfa8c9ced069…` | 312 | 0 (e mais 6x isolado: 0,0,0,0,0,0) |
| 31 | 1790121452 | `icd-wgp.so` | `aa03cdbf0e12…` **= build "experimental" do P6.2 §0k** | 0 | 0 |

## Leitura

Nenhuma coluna de resultado correlaciona com o conteúdo do binário. A
mesma sequência exata, rodada duas vezes, dá padrões quase disjuntos de
onde `312` aparece. `icd-pscu.so` isolado e repetido 7 vezes ao todo (1 no
lote 1, 1 no lote 2, 5 extras) deu `312` uma vez e `0` seis vezes — ~14%,
consistente com um evento raro e não determinístico, não com uma
propriedade do binário.

Não commitados os próprios arquivos `.so` (111 MB × 31 = ~3.4 GB,
totalmente reproduzíveis a partir do patch em
[`0001-p63-experiments-as-found.patch`](0001-p63-experiments-as-found.patch)
aplicado sobre o commit base). Só o registro é preservado aqui.
