# 0020 — VOPD indevido corrigido no Xclipse 940

2026-10-02, SM-S926B / Android 16 / uid shell, sem root. Mesa
`26.3.0-devel`, base `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.
**Produção 0001–0020**, sem addon; jogos **NOT TESTED** nesta versão.

## Causa concreta e contraprova

`radv_shader.c` manda `has_vopd=false` para o ACO no Xclipse híbrido.
`aco_ir.cpp` copia a flag, mas `schedule_vopd` ignorava-a e emitia instruções
dual-issue (`v_dual_mov_b32`) em wave32. O patch 0020 acrescenta a checagem
da capacidade ao guard; mantém gfx_level/wave_size, sem forçar wave64.
O guard equivalente existe no JimVulkan `a541db3`, comparado localmente.

Uma contraprova isolada com o mesmo probe/shader, cache desativado, processos
sequenciais e sem Cuphead/GTA abertos:

| Driver / único controle | Readback `robust_texel` | VOPD no dump final | GTO |
| --- | --- | --- | --- |
| 0019 padrão | wrong=32, 32 sentinels; guardas=0 | sim | 211→212 |
| Mesmo 0019, `ACO_DEBUG=nosched-vopd` | wrong=0, guardas=0 | não | 212→212 |
| 0020 padrão, sem ACO_DEBUG | wrong=0, guardas=0 | não | 212→212 |

[Baseline](raw/baseline-confirm.log), [controle](raw/control-confirm.log),
[0020](raw/fixed-confirm.log). Snapshots de GTO e hashes estão em `raw/`.
Antes houve outra reprodução 0019 FAIL/wave64 PASS, GTO 209→210 na janela
das duas chamadas; a tabela acima tem contadores delimitados por chamada.

**PROVEN:** o compilador emitia VOPD apesar da capacidade negativa e isso
quebrava este caso nativo. **Não proven:** que todos os hangs/corrupções dos
jogos tenham essa causa. Não mudar essa classificação sem gameplay/readback.

## Validação do fix de produção

- Replay **20 patches / 103 arquivos PASS**, [manifesto](production20-replay.json).
- Sete casos compute × padrão/wave64 = **14 PASS**: robust/null buffer,
  robust/null texel, robust/null image, descriptor array + dynamic offsets.
  `wrong=0`, `guard_violations=0`; todos os snapshots mantêm GTO=211.
  Para `robust_image`, agora também se lê a imagem após imageStore:
  dois texels `0x76543211/12` corretos, guardas de readback intactas.
  [Logs](raw/p72-compute/exits.txt), [verificação](verified.json).
- Graphics: **220/220 = 0019**, zero faltantes/diferenças em 57 cenas;
  triângulo 3/3, opaque/native-dma PASS, AHB 14/14, image-memory
  quatro rodadas / 256 MiB / wrong=0 / guardas=0. O runner histórico
  `run-diag3-regression-device.sh` foi reutilizado; seu rótulo "diag3" no
  output **não identifica a versão do SO**, que aqui é 0020 sem logger.
  [Comparação](raw/compare.txt), GTO 211→211.
- ABI **9 PASS / 3 UNSUPPORTED / 0 FAIL**, P6 **35 / 2 / 0** com controles ACO:
  workgroups, múltiplos VGPRs, ALUs, constantes, CFG achatado preservados.
  [ABI](raw/compute-abi.log), [P6](raw/compute-p6.log), GTO 211→211.
- `texture`, `textureGrad`, `textureGradOffset`: tamanhos 64×64, 257×129,
  1280×720 e 1920×1080; 0020 duas rodadas/256 MiB: todos os readbacks
  exatos, guardas=0, GTO estável. 0019 e Samsung já passaram nos controles
  de uma rodada/sem pressão. **Não copiamos partial-NSA do 920:** o caso
  do 940 com tail de três VGPRs já funcionava antes da mudança.
- Transform feedback **continua FAIL**: XFB padrão wrong=33/bytes=0,
  query=0/0 e GTO 210→211. Runner interrompido nesse ponto; XFB resume e
  repetição wave64 de XFB não executados. Não escondido no total de compute.
- Testes host do verificador: 6 PASS; rejeitam VOPD residual, leitura ruim,
  falta de image-store e contador de timeout inconsistente.
  Mais 19 testes existentes de coleta/parser/logger PASS; shell syntax PASS.

## Artefato entregue

`AMD_RADV_Quasar_v0.2.0.zip`, ID **Quasar-v0.2.0-0020**, minApi=34:

- ZIP **4 387 364 B**, SHA256
  `436e6582e971248639c51bcc595d19e9d4580c3559f59bffe141d13227eab4a4`.
- SO stripped **18 261 528 B**, SHA256
  `2f9f3b196235139c897cd78e7ff9d00cb264cf907128d8650ab6e39f7286ab2b`.
- ELF64/AArch64, build ID `07a73ed526921ef7464f629e1d3f5f4c1e0186aa`;
  dependências Android: hardware/log/nativewindow/sync/m/dl/c.
- ZIP contém só `meta.json` + `vulkan.quasar.so` na raiz; hash do SO extraído
  em memória bate. ZIP em Downloads do PC e `/sdcard/Download/` do telefone,
  hash remoto igual. Pacotes anteriores preservados; seleção/config do app
  **não alteradas**. [Manifesto](artifact-manifest.json).

Build incremental NDK r29, Ninja nativo/Meson. Duas falhas ambientais antes
do build final: NINJA ausente no ambiente da regeneração; depois thin archive
antigo retinha o objeto removido do addon. Archive movido para o diretório
ignorado de evidência e reconstruído, sem apagar fontes. Link final PASS.

## Limites e próximo passo

Cuphead/GTA com este ZIP: **NOT TESTED**. Corrupção visual: **OPEN**.
Testar a mesma carga/configuração trocando apenas o ICD, sem acrescentar
`nosched-vopd` ou forçar wave64 (0020 já aplica a capacidade no código).
Este pacote é produção: WAIT_AVAILABLE, observador/reset e UF0 dos diag3/4
não estão nele. Não apresentar diag4→0020 como A/B de uma única variável.
Não é fix de timeout nem aumento de limite; o guard original permanece.

O underflow do logger (`age_ms=18446744073709`) e o gate de `no_delay_alu`
não são alterados nesta rodada; isso não invalida a contraprova VOPD acima.
Docs/código acessíveis pelos dois caminhos da junction. Sem novo commit/push.

Reproduzir verificação no PC:

```sh
python quasar/scripts/verify-mesa-series.py <mesa-0020-sem-addon> <novo.json>
python quasar/scripts/verify-vopd-fix.py <raw/baseline-confirm.log> <raw/control-confirm.log> <raw/fixed-confirm.log> <raw/p72-compute> <novo.json>
python -m unittest discover -s quasar/tests -p test_vopd_fix_verifier.py -v
```

No aparelho, após preparar diretório novo e verificar que nenhum jogo está
aberto: `sh run-vopd-fix-device.sh <dir>` e
`sh run-image-grad-device.sh <dir> <icd> <rotulo> 2 256`.
Não repetir o baseline defeituoso em loop: ele causa timeout real da GPU.
