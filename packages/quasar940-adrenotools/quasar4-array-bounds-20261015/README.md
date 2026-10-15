# Quasar v0.3.7 — limites de arrays

[Pacote AdrenoTools](Quasar-v0.3.7-bounds.zip), copiado para `/sdcard/Download/Quasar-v0.3.7-bounds.zip` em 15/10 às 13:25 (Brasília), com SHA-256 conferido no celular. A importação/seleção no aplicativo fica com o usuário.

A análise NIR resolve cópias bit-exatas do índice antes de consultar seu limite. Isso permite ao passe existente reduzir arrays aos elementos comprovadamente necessários. No N-body com grupo 256, a memória compartilhada compilada passa de 16 para 4 KiB, preservando shader, dados e constantes de especialização. O cache passa a `quasar-array-bounds-abi-v6`, com UUID diferente para impedir reaproveitamento dos shaders antigos.

Em três pares de execuções, o cálculo pesado isolado de 36.864 partículas passou de 10,246 ms na v0.3.6 para 9,110 ms: **11,1% menos tempo de GPU**. Foram sete amostras após aquecimento por execução, oito dispatches dependentes por amostra e normalização por dispatch. As 42 amostras registraram clock e limite iguais em `800000`, depois de o usuário confirmar o aparelho parado. Nenhum clock foi forçado. O resultado não mede o frame completo do Faux nem ganho de FPS em jogos.

Passaram 17 registros do binário final, incluindo 20 novos casos de arrays, compute contra CPU, OIT, HDR, limpezas, desenhos completos/parciais, BufferQueue GPU-only e identidade do cache. Contadores de falha estáveis. Faux v0.3.7, jogos, CTS e scanout físico permanecem pendentes. O aplicativo e as configurações do celular não foram alterados. A base Mesa e o BCn continuam os da v0.3.6; a migração separada segue pendente.

- Driver: `889b1e439b69b3ac57f09bfae729c73d135c97f4be19ba935b92a96ac7e15c2d`.
- ZIP do driver: `c9306483ca50b0ec018f9347e91f1af490bbdfc6949574ee05aa4bc3aade3006`.
- [ZIP de fontes/evidências](Quasar-v0.3.7-bounds-source-evidence.zip): `856a261efd4cd3b0d11a6f3fa46add28498719e8786024848e84a7905fca8ef3`.
- Perfil: `484a07b73e1ddf05c230a37651f4dd0772999996161a31c425cc3b96c2a61e56`.

[Implementação e reprodução](../../../quasar/radv-integration/magellan-quasar4-array-bounds/README.md). [Evidências e limites](../../../data/devices/SM-S926B/2026-10-15-array-bounds/README.md). São 41 patches, 157 entradas de fonte e 65 inputs externos conferidos sobre Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, versão 26.3.0-devel.
