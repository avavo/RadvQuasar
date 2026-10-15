# Desempenho — 15/10/2026

Driver Quasar v0.3.5, SHA-256 `61093c84743a15ea0e2bd98e99230718226f048156708ad3c6092123bd61a7c1`.

Os [13 registros nativos](public/native-results.json) passaram no SM-S926B. Cobrem desenho completo e parcial, 11 casos de limpeza, HDR, N-body, três pares de políticas de limpeza e duas swapchains GPU-only. Cada registro deriva de logs locais preservados e informa seus hashes e o hash do executável. Não há erros de pixels/sentinelas nos critérios indicados nem novos contadores de falha de GPU.

[Limpeza linear](public/clear-performance.json): nas cargas grandes, o tempo de GPU caiu aproximadamente 23–40%. A comparação usa o mesmo binário com o preenchimento ligado/desligado, três execuções por política e sete amostras por execução. A política não altera imagens pequenas. A medição refere-se à limpeza de attachments, sem estabelecer ganho de FPS total.

[Cache de opções](public/options-performance.json): ganhos nas consultas concorrentes e em listas maiores; com apenas quatro entradas e uma thread, o candidato ficou aproximadamente 3% mais lento no microbenchmark. Afinidade de CPU foi aplicada somente aos workers desse teste. O teste do host confere publicação concorrente, colisões, valores ausentes, identidade de chave e limites. [Implementação e limites](../../../../quasar/radv-integration/magellan-quasar4-performance/README.md).

Os primeiros experimentos foram excluídos das evidências finais: hash inicial mais caro, preenchimento em imagens pequenas e probe antigo de apresentação com liberação duplicada. Os registros finais usam os fontes e executáveis conferidos no empacotamento. A comparação de políticas de limpeza usa exclusivamente o hash de driver acima.

O benchmark HDR próprio usa formatos de 16 e 32 bits por canal, múltiplos alvos e blur de 25 amostras; não reproduz toda a aplicação. O N-body utiliza como fixture um shader lido de uma cópia local do APK do Faux e confere resultados contra CPU. Nenhum APK ou código extraído do aplicativo é publicado nestas evidências. Não houve alteração/operação do Faux nem mudança de configuração do celular. Faux v0.3.5, jogos, CTS e scanout físico permanecem pendentes.
