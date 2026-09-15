# Renomeação para Quasar e organização da árvore

## Feito

- Tarefa renomeada para Quasar.
- Código ativo movido para quasar/:src/include/tools/tests/scripts/compat/
  profiles/docs, Meson, README, BUILDING e ignore do módulo. Inventário moves.json.
- Nome Meson e apresentação do projeto/probe atualizados; documentação principal
  usa Quasar. SGPU/Xclipse e nomes verdadeiros de APIs, hardware e upstream ficam.
- A pedido do usuário, antiga pasta residual foi movida integralmente para
  archive/radv-xclipse940/:104 entradas preservadas, incluindo builds e cache
  Mesa. Inventário em archive-move.json; não ficou radv-xclipse940/ na raiz.
- Scripts e auditorias atuais adaptados para caminhos de código/cache novos.
  build-nir-client.ps1 aceita -Dependencies e usa o cache arquivado por padrão.
  .gitignore protege esse cache de inclusão acidental.
- Novo build NIR host/Android, cinco probes Android com análise estática,
  76 checks host e159 auditorias passaram. XIR foi validada em40 submits
  depois de reconectar ADB; relatório ../2026-09-14-xir-resource-01/RESULTS.md.

Não houve substituição textual dentro de capturas, logs, manifests antigos,
snapshots de builds, código/kernel vendor, pacotes históricos ou bibliotecas
Mesa. Conteúdo/hashes históricos preservados; auditorias mudaram somente os
caminhos necessários, sem relaxar seus resultados esperados. Os registros
originais continuam com paths absolutos da época: consultar este mapa para
localizá-los; não confundir renomeação com recaptura.

## Mapa de caminhos

| Caminho antigo | Atual |
| --- | --- |
|radv-xclipse940/src,include,scripts,tools,tests,compat,profiles,docs|quasar/mesmos subdiretórios|
|radv-xclipse940/build-*|archive/radv-xclipse940/build-*|
|radv-xclipse940/deps-nir-20260907|archive/radv-xclipse940/deps-nir-20260907|
|data/devices, vendor, packages|sem mudança|

Recompilações de Mesa devem usar as configurações ativas atualizadas e um
diretório novo; compile_commands/ninja antigos contêm caminhos da época e
não foram regravados. O reuso das bibliotecas existentes foi verificado por
build e76 checks host após a mudança do cache.

## Pendência explícita

A raiz física C:/Users/alvaro/Documents/radv **não** pôde ser renomeada para
C:/Users/alvaro/Documents/Quasar: Windows informou arquivo em uso por outro
processo. Falha/exit1 em root-rename.json. Não houve mudança parcial, junction
ou encerramento forçado de processos. O rename da raiz exige liberar a pasta
primeiro; a árvore interna e a identidade ativa já são Quasar.

O remote GitHub permanece https://github.com/avavo/RadvXclipse.git. Não houve
rename remoto, push, commit ou staging de arquivos. Esta foi uma migração local;
branding não implica renomear um repositório no servidor.

## Reprodução atual

```powershell
./quasar/scripts/build-nir-client.ps1 -HostOnly -OutputDirectory quasar/build-host-new-01
./quasar/scripts/build-nir-client.ps1 -MesaBuild archive/radv-xclipse940/deps-nir-20260907/build-android-repro -OutputDirectory quasar/build-android-new-01
./quasar/scripts/build-android.ps1 -Analyze -OutputDirectory quasar/build-probes-new-01
```

Auditoria: python -m unittest discover -s quasar/tests -p '*evidence.py'.
Usar saídas novas. Não executar o binário experimental arquivado
build-ab256-lastword-20260914-01 como se tivesse validação GPU:3fffc foi
preparado e desativado antes de submit quando o usuário mudou de direção.
