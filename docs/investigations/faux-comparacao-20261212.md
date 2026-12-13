# FauxVkTest: comparação na Xclipse 940

Em 12/12/2026 foram executados os checks nativos do FauxVkTest 1.37 no aparelho, sob o UID do aplicativo, pelo AdrenoTools, usando o mesmo executável instalado. Os binários são 0.4.9a original com `QUASAR_RAM=1`, 0.4.9k com `QUASAR_RAM=0` (BCnShim) e 0.4.9k com `QUASAR_RAM=1` (driver interno comprimido). Essas execuções isoladas não são o teste completo acionado pela interface.

| Check | 0.4.9a RAM=1 | 0.4.9k RAM=0 | 0.4.9k RAM=1 |
| --- | --- | --- | --- |
| `claim.texture_compression_bc` | passa | passa | passa |
| `bc.bc1_decode` / `bc.bc3_decode` | passam | passam | passam |
| `perf.bc_texture_stats`, limite externo de 240 s | passa | passa | passa |
| `compat.nested_map` | SIGSEGV | SIGSEGV | SIGSEGV |
| `wsi.present_wait` | passa | falha, retorna -7 | passa |

No relatório completo salvo pelo aplicativo para a 0.4.9j, as três primeiras verificações de BC passaram, mas `perf.bc_texture_stats` foi classificado como `hung`. O log desse processo mostra BCnShim ativo, cache de pipeline e kernels sem diretório, e uma compilação de 9,27 s ainda em andamento. Em uma repetição isolada com RAM=0, duas compilações levaram 9,27 e 23,90 s e a thread esperou 32,65 s antes de concluir; portanto o tempo do cold start é uma hipótese forte para o timeout do aplicativo, não prova de que todos os travamentos têm essa causa. Não foram modificadas as configurações globais do BCnShim.

O relatório completo de 0.4.8 também registrou SIGSEGV em `compat.nested_map`; o Samsung passou. O tombstone da 0.4.9j mostra falha ao escrever no endereço retornado por dois mapeamentos, depois da liberação de um deles. No Quasar atualizado, o mapeamento da 940 permanece vivo até o último unmap. Os checks isolados do Faux passaram no driver de desenvolvimento, com e sem BCnShim, e verificaram os dois valores pela GPU. Mapeamento aninhado é tratado como compatibilidade para aplicativos, não como exigência da API Vulkan para aplicações conformes.

No `wsi.present_wait`, a chamada do shim impedia a detecção do carregador Android; o driver retornava `VK_ERROR_EXTENSION_NOT_PRESENT`. A versão corrigida procura o carregador Vulkan já carregado, priorizando a cópia memfd do AdrenoTools, sem abrir outro carregador. O check isolado do Faux passou na correção experimental com RAM=0. O resultado anterior sob root tinha passado mesmo sem correção, por isso a comparação principal usa o UID do aplicativo.

Na 0.4.9l compilada com ThinLTO, usando a biblioteca exata extraída do ZIP final, `compat.nested_map`, `wsi.present_wait`, `claim.texture_compression_bc`, `bc.bc1_decode`, `bc.bc3_decode` e `perf.bc_texture_stats` passaram no FauxVkTest com RAM=0 e com RAM=1, todos executados sob o UID do aplicativo. A medição isolada teve limite externo de 240 s e não comprova que o relatório completo do aplicativo não a interrompa antes.

## Extensões

Enumerando no aparelho as extensões de dispositivo, o BCnShim da 0.4.9k com RAM=0 não anuncia `VK_EXT_shader_module_identifier`, `VK_KHR_acceleration_structure`, `VK_KHR_ray_query`, `VK_KHR_ray_tracing_maintenance1`, `VK_KHR_ray_tracing_pipeline` e `VK_KHR_ray_tracing_position_fetch`; a mesma biblioteca com RAM=1 anuncia as seis. O shim é um binário de terceiro e não há fonte disponível no PR. Não é seguro simplesmente anunciar recursos que o shim filtra sem validar o encaminhamento e o funcionamento deles.

`VK_EXT_shader_early_and_late_fragment_tests`, `VK_EXT_vertex_address_binding_unrestricted` e `VK_KHR_maintenance12` aparecem nos dois perfis da 0.4.9k e na 0.4.9a verificada. `VK_NV_raw_access_chains` não aparece em nenhum dos três binários consultados. A 0.4.9a anuncia `VK_KHR_cooperative_matrix` e `VK_EXT_cooperative_matrix_maintenance1`; a 0.4.9k não os anuncia no padrão em nenhum perfil.

Os dados de capacidades e logs dos testes foram mantidos localmente, pois podem conter informações do dispositivo e dos aplicativos. Esses testes não reproduzem nem corrigem comprovadamente o reinício do RDR2.

## Sessão RDR2 posterior

Ao iniciar o RDR2 com o BCnShim da 0.4.9l, o `sc_guard` informou uma lista antiga de shaders e recusou repetidamente uma pipeline gráfica com erro -13. Foi adicionado `app.rdr2.exe.sc_hoist=0` ao arquivo de configuração automática no cache privado do Winlator, preservando uma cópia do arquivo anterior. Isso não altera o arquivo global do BCnShim. Em nova execução o log deixou de atribuir a recusa ao `sc_hoist`, mas o mesmo shader continuou bloqueado. A lista de bloqueio foi preservada. O usuário informou que o jogo entrou apesar desse alerta; a sessão ainda estava em acompanhamento. O resultado não identifica a causa do reinício anteriormente observado.
