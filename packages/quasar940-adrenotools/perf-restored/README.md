# Perf-restored — desempenho mantido, BCn/ASTC recentes retirados

**Perfil ativo em 06/10/2026**, após o usuário solicitar recolocar desempenho.
Composição exata: **0001–0029 + 0033–0039** (36 patches), sobre Mesa
`26.3.0-devel` / `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.

- Recolocados 0033 ADPF, 0034 CPU, 0035 GPU, 0036 compilador, 0037
  memória/cache e 0038 lifecycle/concorrência/escopo ADPF.
- Mantidos 0024 driverID e 0039 nome Xclipse 940. O nome evita a falha de
  seleção já comprovada na camada BCn instalada; não é algoritmo de decode.
- **0030/0031 BCn e 0032 BCn→ASTC ausentes**, assim como addons upload/draw.
  BC4–BC7 retornam à implementação/limites anteriores ao 0030. Não significa
  remover os decoders upstream nem o suporte nativo BC1–BC3.
- Espera segura modo 1, flush all e opções conservadoras permanecem default.
  FEX, Wine e configurações do contêiner não foram alterados.

## Verificação

[Replay](../../../data/devices/SM-S926B/2026-10-06-cuphead-upload-36/replay-perf-restored.json):
**36 patches / 113 arquivos PASS**. Aplicação de 0033–0039 diretamente sobre
a fonte rollback29 passou sem adaptar algoritmos BCn/ASTC. Build Android
**163/163 PASS**. Esta composição não pode ser verificada com `--through 39`,
pois aquele comando inclui os patches retirados; usar **`--profile perf-restored`**.

`build-astc-package.ps1` agora assume `perf-restored` e exige o replay do
perfil com números exatos 1–29/33–39, sem addon. Metadados/ELF64 AArch64,
conteúdo do ZIP e hashes conferidos. Histórico preservado, sem reset/force-push.

**Cuphead: título/tutorial TESTED / PASS visual em screenshots**, pacote
confirmado em maps e gameplay correto confirmado pelo usuário. Rollback29
e r2 foram FAIL visual. Validação de todas as fases/efeitos permanece aberta;
nenhum oracle pixel-a-pixel ou benchmark pareado foi executado nessa sessão.
Qual dos três patches retirados causava a falha não está isolado. ADPF real
ficou indisponível; não atribuir FPS ou correção visual aos hints.

## Entrega

ZIP `AMD_RADV_Quasar_v0.2.5_perf-restored.zip` no Download PC/celular,
4.394.400 bytes; SHA256
`7216d7ff4da750ca72516e6ca05e69acdb1b672f18f889e8184b2262b3171885`.
SO 18.267.200 bytes; SHA256
`9ee6e05536259d79d502546406b5a087b0a13dc1a220f43ed57c74fb342a7a3e`.
[Manifest](../../../data/devices/SM-S926B/2026-10-06-cuphead-upload-36/manifest-perf-restored.json),
[resultados/limites](../../../data/devices/SM-S926B/2026-10-06-cuphead-upload-36/RESULTS.md)
e [perfil ativo](../../../quasar/radv-integration/mesa-26.3-devel/active-profile.json).
