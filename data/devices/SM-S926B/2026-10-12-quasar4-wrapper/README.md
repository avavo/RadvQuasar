# VK_QUASAR: bloqueio no Wrapper do Winlator

Data: 2026-10-12. Winlator instalado: 7.1.4x-cmod, pacote
`com.winlator.vanilla`. [Resultado e hashes](public/diagnosis.json).

O ZIP enviado pelo usuário, `Downloads/Quasar-v0.2.6.zip`, contém
`vulkan.quasar.so` com SHA-256
`40285e7c62e11c7a39ee3fff5c5c633574f2817c897d3b19882518ed45807334`,
igual ao candidato experimental testado. Os quatro nomes e entrypoints
estão presentes nesse binário; não é um ZIP anterior sem a implementação.

Sonda CPU, sem criar device nem submeter GPU work, em diretório isolado
do cache do app. Mesmo driver em todas as rotas. Nenhum driver selecionado,
Wrapper, container ou propriedade global foi alterado.

| Rota | `RADV_QUASAR_EXPERIMENTAL_EXTENSIONS` | QUASAR anunciadas | Log |
| --- | --- | --- | --- |
| ICD direto | 0 | 0 | direct-0 (`direct-0.log`, arquivo privado local) |
| ICD direto | 1 | 4 | direct-1 (`direct-1.log`, arquivo privado local) |
| Loader Android + Wrapper instalado + AdrenoTools | 0 | 0 | wrapper-0 (`wrapper-0.log`, arquivo privado local) |
| Loader Android + Wrapper instalado + AdrenoTools | 1 | 0 | wrapper-1 (`wrapper-1.log`, arquivo privado local) |

Todos os códigos de saída são zero; contadores GPU iguais antes/depois.
O Wrapper instalado não contém strings `VK_QUASAR_*`. Nas cópias locais
de fonte Wrapper, `wrapper_setup_device_extensions` descarta nomes ausentes
de seu registry compilado. A revisão exata que gerou o binário instalado
não foi estabelecida; a enumeração medida prova que as quatro não passam.

São dois pontos diferentes: opt-in é obrigatório no ICD; mesmo com opt-in,
esse Wrapper não expõe as extensões. Portanto ativar a variável ou trocar
somente o ZIP do driver não resolve o caminho medido.

A integração precisa incluir registry/enumeração, features/properties,
resolução dos dez comandos privados, tradução dos handles Wrapper para
os handles do ICD e encaminhamento dos metadados de submit. Expor somente
os nomes sem esses mecanismos anunciaria suporte incompleto.
O caminho adicional WineVulkan/Box64/ARM64EC, usado por programas Windows,
não foi testado nesta sonda e também precisa ser avaliado na integração.

[Runner reproduzível](../../../../quasar/scripts/run-quasar-hints-wrapper-enum.sh),
[SDK do driver](../../../../quasar/extensions/README.md).
