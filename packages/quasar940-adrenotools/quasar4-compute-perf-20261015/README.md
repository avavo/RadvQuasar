# Quasar v0.3.6 — compute

[Pacote AdrenoTools](Quasar-v0.3.6-compute.zip), copiado para `/sdcard/Download/Quasar-v0.3.6-compute.zip` em 15/10 às 11:37 (Brasília), com SHA-256 conferido no celular. A importação/seleção no aplicativo fica com o usuário.

O limite agressivo de desenrolamento de loops compute da Xclipse 940 passa de 128 para 256. Em três comparações por versão, o cálculo isolado de velocidades N-body com grupo 256/shared 1024 caiu de 2,341 para 1,979 ms na carga de 18.432 partículas e de 9,132 para 7,485 ms na de 36.864: reduções de 15,4% e 18,0%. Cada amostra agrupa 32 dispatches dependentes e o resultado é normalizado por dispatch. O controle com grupo 128 ficou praticamente igual. Esses números não são o frame completo do Faux nem ganho de FPS de jogo.

A identidade de cache foi alterada e conferida no aparelho para impedir o reaproveitamento de shaders compilados com a política anterior. O pacote mantém as melhorias de limpeza linear e cache de opções da v0.3.5, as correções de swapchain e a base Mesa/BCn anterior. A migração Mesa/BCn continua em andamento.

Passaram 15 registros do binário final: compute contra CPU, resolve OIT, HDR, limpezas, desenhos completos/parciais, apresentação BufferQueue e consulta de identidade do cache. Contadores de falha estáveis. Não houve alteração ou operação do Faux nem mudança das configurações do celular. OIT não recebe otimização nova nesta versão; as tentativas não mostraram ganho consistente. Faux v0.3.6, jogos, CTS, scanout físico e ganho de FPS total permanecem sem validação.

- Driver: `ad3e5a480fe89dcd34d6dc51439c6d4a96b524e6e7a06e4e162e16826007636e`.
- ZIP do driver: `33557822abc75452cb2747a16010dd1fa46d3f17a95a81a1029f9b45a73ece2d`.
- [ZIP de fontes/evidências](Quasar-v0.3.6-compute-source-evidence.zip): `fbe46c18c8e667de0b9135fea0c8490d7ac871455e85fa84218b2d858f75501d`.
- Perfil: `39f7c73eeda1a690ec71061b134c7b5f05d432d9df9ab8f39a7e6a8471d28a01`.

[Implementação e reprodução](../../../quasar/radv-integration/magellan-quasar4-compute-perf/README.md). [Evidências e limites](../../../data/devices/SM-S926B/2026-10-15-compute-performance/README.md). São 40 patches, 156 entradas de fonte e 65 inputs externos conferidos sobre Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, versão 26.3.0-devel.
