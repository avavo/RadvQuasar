# Estado consolidado do port — 2026-09-07

**Último avanço: saída e descritor relocados; descritor construído pelo probe.**
Seis submits positivos e controle sem dispatch passaram. O snapshot de descritor
Samsung já não é necessário no modo construído. Programa/metadata seguem em VA
fixa; próximo bloqueio é sua separação e relocação.
[Evidências e limites](data/devices/SM-S926B/2026-09-07-relocation-01/RESULTS.md).

## Marco anterior — shader conhecido

**Atualização mais recente: primeiro shader compute executado via submit próprio.**
Quatro testes com fence/readback passaram, usando programa compilado e capturado
do driver Samsung, sem Vulkan/libdrm no processo de submit. Controle sem dispatch:
fence conclui e memória permanece intacta. Ainda não há compilador independente
nem RADV funcional; shader/dados usam VAs fixos da captura.
[Evidências e próximo bloqueio: ABI de recursos/relocação](data/devices/SM-S926B/2026-09-07-shader-01/RESULTS.md).

## Marco anterior da mesma data — command processor

**Marco atual: primeira execução GPU verificável via command processor no SM-S926B.**
BO → VA_MAP → BO_LIST → IB → CS_SUBMIT → WAIT_CS/fence → CPU readback passou
em quatro submits, com três valores de saída e guardas intactas. Não é shader
nem RADV/Vulkan funcional. O primeiro submit falhou com page fault na VA do IB;
adicionar somente EXECUTABLE ao mapeamento do IB resolveu o caso.

[Resultados completos, falha preservada e ponto de retomada](data/devices/SM-S926B/2026-09-07-cs-01/RESULTS.md).
Próximo bloqueio: shader mínimo e estado de dispatch SGPU com origem comprovada.
Probe: `radv-xclipse940/tools/sgpu-cs-probe.c`; build validado: `build-cs-20260907-02`.

## Snapshot histórico preservado — 2026-09-06

The table and paragraphs below are the 2026-09-06 snapshot. They intentionally
retain the then-current “CS pending” wording; the 2026-09-07 reports above are
the authoritative update.

O trabalho avançou para **memória/VM, importação e sincronização por CPU validadas
no SM-S926B via ADB**, sem root e com SELinux Enforcing. Ainda não há prova de
submissão ou execução de shader pela GPU por estes probes.

[Resultados e logs da execução no aparelho](data/devices/SM-S926B/2026-09-06-bringup/RESULTS.md).
O contrato para continuar no estágio CS está em
[CS_BRINGUP.md](radv-xclipse940/docs/CS_BRINGUP.md).

O achado principal é um defeito verificável no `test_standalone` fornecido: passa
tipo `1` a `amdgpu_bo_import`, enquanto a biblioteca fornecida exige `2` para
DMA-BUF e retorna `-1` para `1` antes de PRIME. O antigo diagnóstico de heap
incompatível não pode ser inferido desse erro. O substituto é
`radv-xclipse940/build-android/sgpu-import-probe`, com fonte disponível.

| Área | Evidência e estado atual |
| --- | --- |
| Identidade | IDs Vulkan/DRM separados; ID Vulkan corrigido para `0x02600200` conforme JSON |
| Memória nativa | Novo probe passou GEM_CREATE, CPU, VA_MAP/UNMAP e CLOSE; 10/10 repetições |
| Importação | PRIME e libdrm passaram em system/system-uncached; 4 KiB e 64 KiB via libdrm; 10/10 repetições |
| VA de BO importado | Map/unmap passou nos dois heaps |
| Contexto e sync_file | Criação/liberação, CPU signal/wait, export/import e timeout após reset passaram |
| Build | NDK r27/API 34/AArch64; manifest de hashes e análise estática |
| Testes host | Código C de perfil/VA executado no PC; auditoria estática do binário antigo |
| CS, fence e compute GPU | Ainda não implementados nos novos probes nem demonstrados por eles |
| Integração RADV/Eden/WSI | Pendente; os binários empacotados não comprovam execução independente |

Próximo marco: CS mínimo e fence GPU, seguidos de shader com readback GPU.
Syncobj sinalizado por CPU não comprova conclusão de trabalho GPU. O aparelho
conectado é SM-S926B; as capturas antigas SM-S721B permanecem separadas. O hash
da libdrm do SM-S926B corresponde exatamente ao binário auditado.

- [Achados, hashes e endereços ELF](radv-xclipse940/docs/LOCAL_FINDINGS.md)
- [Build, testes e comandos para o aparelho](radv-xclipse940/BUILDING.md)
- [Validação local: 13 testes, build e limites](radv-xclipse940/docs/VALIDATION-2026-09-06.md)

Os documentos antigos permanecem como histórico. Em particular, dizer que toda
VA/VM está sem evidência contradiz `probe_SM-S721B.txt`; dizer que o port está
completo contradiz a ausência de execução demonstrada e de integração fonte validada.
