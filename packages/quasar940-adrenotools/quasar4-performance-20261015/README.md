# Quasar v0.3.5 — desempenho

[Pacote para AdrenoTools](Quasar-v0.3.5-perf.zip). Seleção pelo usuário no aplicativo que carrega drivers personalizados. O pacote preserva a correção de swapchain da v0.3.3 e a tradução direta de registradores da v0.3.4.

O ZIP foi copiado para `/sdcard/Download/Quasar-v0.3.5-perf.zip` em 15/10 às 10:48 (Brasília), com SHA-256 conferido depois da transferência. A seleção do driver no aplicativo ficou com o usuário.

Duas mudanças: preenchimento de memória para loadOps de limpeza completos em superfícies lineares elegíveis com pelo menos 1 MiB, adaptado do experimento do Jim; consultas já armazenadas de opções sem uma trava global entre leitores. A limpeza linear grande reduziu seu tempo de GPU em cerca de 23–40% nos testes isolados. O ganho de consultas depende da quantidade de entradas e threads. Não foi estabelecido ganho de FPS total.

Passaram 13 registros de testes nativos: 11 casos de limpeza com formatos diferentes e sentinelas da memória da imagem; renderização completa e com scissor; HDR; N-body; apresentação BufferQueue em 1440×3120 e 64×64; comparações de política. Contadores de falha estáveis, nenhum erro nos critérios de pixels e sentinelas. A suíte Faux v0.3.5 e jogos permanecem sem validação.

- Driver: `61093c84743a15ea0e2bd98e99230718226f048156708ad3c6092123bd61a7c1`.
- ZIP do driver: `3d4ad40a5cdcd11b98dc6e726976a501a14ef37b7a387369a54f1c09dc7b9e4f`.
- ZIP de fontes/evidências: `c265bb58248aa9115b8b2ed375e6b6c171baf87c90fbd337f9ce9f1f8405676b`.
- Perfil: `0e0e209a3b5f473b0bf1e231ff753cdae1b36f26addcc5e561372dbfc729115b`.

[Implementação, referência do Jim, fontes técnicas e reprodução](../../../quasar/radv-integration/magellan-quasar4-performance/README.md). [Evidências derivadas](../../../data/devices/SM-S926B/2026-10-15-performance/README.md). A base continua Mesa 26.3.0-devel, commit `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`; a migração de base e BCn permanece em andamento.

O agente não operou nem alterou o Faux. Não foram modificados rotação, clocks, políticas térmicas ou configuração do celular. O probe de apresentação teve sua liberação duplicada de command buffer corrigida antes das novas execuções desta versão.
