# Rollback29 — retorno histórico à fonte geom7

Perfil entregue em 2026-10-06, solicitado pelo usuário: **0001–0029**, sobre
Mesa `26.3.0-devel` / `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.
Não inclui 0030–0039 nem addons upload/draw. Retira as alterações recentes
BCn/ASTC, desempenho, GPU, memória, compilador, CPU e ADPF. Não altera
FEX, Wine nem configurações do contêiner. Preserva os fixes anteriores.

**Substituído no mesmo dia por [perf-restored](../perf-restored/README.md)**:
o usuário solicitou explicitamente recolocar as alterações de desempenho.
Rollback29 não é mais a build ativa. Seu teste FAIL permanece registrado.

## Resultado e limite

**Cuphead: TESTED / FAIL visual, segundo o usuário.** Após a entrega,
o usuário relatou retorno ao visual de antes da correção de identificação.
Não há captura nova confirmando o carregamento desta execução; não inventar
contadores, duração, regressão de FPS ou conclusão causal a partir do relato.

A fonte mantém **0024 (driverID Samsung sob o Wrapper)** e retira
**0039 (nome Xclipse 940)**. Portanto não voltou literalmente ao código
anterior ao 0024. Volta a anunciar `Quasar MAGELLAN`, nome rejeitado pela
camada BCn por nome capturada no Winlator vanilla. Essa incompatibilidade
é PROVEN no reproducer; não explica por si só o glitch restante que também
existia no r2. BC4–BC7 retornam aos limites anteriores ao 0030, com a
emulação antiga desligada por padrão. Este rollback **não é um fix visual**.

## Reprodução e entrega

- Fonte revertida pela aplicação inversa dos addons e 0030–0039;
  [replay](../../../data/devices/SM-S926B/2026-10-06-cuphead-upload-36/replay-rollback29.json):
  **29 patches / 109 arquivos PASS**.
- Build Android final **141/141 PASS**. A primeira tentativa encontrou
  archives thin gerados com referência a objeto ADPF retirado; esses dois
  archives foram movidos para backup e reconstruídos. Não foi falha GPU.
- ZIP entregue ao Download do PC e do celular, hash conferido:
  `AMD_RADV_Quasar_v0.2.5_rollback29.zip`, 4.390.111 bytes,
  SHA256 `8dbf10ee016173ff63513808c147819ec3d25c76a680ad18e9ab1b9d3cdc0e68`.
- SO: 18.264.600 bytes,
  SHA256 `f30f117fad93834c70d4da38c6cee9844875df8a944eee5a92c7810c8beac2a0`.
- [Manifest de build](../../../data/devices/SM-S926B/2026-10-06-cuphead-upload-36/manifest-rollback29.json)
  registra `gpu_tested=false` no momento do empacotamento. O relato posterior
  de falha no jogo está registrado acima, não altera retrospectivamente o manifest.

[Perfil ativo](../../../quasar/radv-integration/mesa-26.3-devel/active-profile.json)
agora é perf-restored, também default de `build-astc-package.ps1`. Para reproduzir rollback29, verificar
a fonte com `verify-mesa-series.py --through 29` e empacotar com
`-Variant rollback29`. Variantes antigas exigem seleção explícita.

Histórico e evidência preservados: não houve reset, exclusão dos commits
anteriores ou force-push. Os patches retirados da build continuam disponíveis
para análise histórica, não estão ativos por terem permanecido no repositório.
