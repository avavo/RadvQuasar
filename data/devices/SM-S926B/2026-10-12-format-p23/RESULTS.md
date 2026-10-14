# P2/P3 — SM-S926B / Xclipse 940

[Relatório com fontes/escopo](../../../../docs/investigations/format-p23-20261012.md) · [Manifest](public/validation.json). SO final `265ae7e9bff4396c6831aa4c0c2af654acb65780dc9a3ec28e7c05df273e9ba1`.

Final: vídeo privado 66 PASS; AHB 20 PASS no ICD e Wrapper; mais 20 PASS em cada tamanho 258×130 e 1920×1080 no ICD. PVRTC1 → RGBA: 36 verificações CPU e 176 GPU PASS, também no Wrapper/stock. Regressão RGB8/P0: 46/37 PASS em ICD/Wrapper; auditoria 252 queries/117 criações PASS.

P010 Android passou com acesso CPU e dois planos no mesmo fd. YUV420 multi-fd não foi importado; P210 não é alocável neste aparelho. Filtragem linear foi retirada dos quatro formatos de 10/12 bits que falharam. `format-delta.json` registra a alteração; nenhuma extensão/flag PVRTC foi habilitada.

`chroma-oracle-private.log` e `final-private.log` preservam as falhas anteriores de filtragem. `baseline-private.log` e os primeiros logs stock contêm tentativas inválidas do probe antigo; servem como diagnóstico, não prova de suporte/operação válida. Logs `release-*`, `wrapper-*`, `p01-regression-*` e os controles stock finais identificam os resultados aceitos.

Todos os snapshots `.before/.after` registram os seis contadores zero/estáveis. Dados sintéticos; sem assets ou serial ADB. Os pequenos readbacks em `raw/chroma-comparison` permitem comparar o padrão de chroma que revelou o erro. Não são capturas de vídeo real.

Sem CTS/validation layers, partidas, MediaCodec/câmera real, GPU-only P010, protected/SBWC, AHB 12 bits ou fallback PVRTC transparente. O benchmark CPU do conversor não mede FPS/tempo de frame do jogo.
