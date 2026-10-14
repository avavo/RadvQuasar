# Winlator: quatro extensões Quasar expostas no Windows

2026-10-12, SM-S926B, Winlator 7.1.4x-cmod, Wine 10 ARM64EC.

[Validação](public/validation.json), enumeração instalada (`installed-enum.calls.log`, arquivo privado local),
dez chamadas privadas (`api.calls.log`, arquivo privado local). Na configuração controlada, a lista
anterior de 197 extensões foi preservada e aumentou para 201 somente com as
quatro Quasar. Esse valor não reproduz a contagem 253 relatada pelo usuário;
o total depende da rota/driver/layers. Os quatro nomes também apareceram pela
rota instalada do contêiner 1 com RADV Quasar, sem forçar o gate no probe.

Correção aplicada ao Wrapper do imagefs e aos módulos Wine PE/Unix do conteúdo
Wine 10-arm64ec-0 e aos winevulkan.dll dos contêineres 1/2. A seleção de driver
do contêiner 2 continua System. Backup no cache do app:
/data/user/0/com.winlator.vanilla/cache/quasar4-backup-20261012-122717

Os testes Windows não submeteram command buffers de GPU. API/lifecycle,
features, metadados de submit, frames, feedback e ADPF passaram; contadores
GPU estáveis. GPU fill/readback foi testado anteriormente no Wrapper/ICD.
Não houve validação de jogos nem medição de FPS.

A primeira tentativa de shadow Wine resolveu o symlink do ntdll para o
conteúdo antigo, carregando o módulo Unix antigo com a DLL nova. Copiar o
ntdll para a raiz isolada corrigiu essa resolução. O módulo foi baseado no
Vulkan do Proton 10 com driver interface v35 e registry v1.4.318, preservando
interop Win32 e os dois nomes auxiliares VR presentes na instalação anterior.

ZIP AdrenoTools: somente meta.json e vulkan.quasar.so, sem instalador/fonte.
Os componentes de integração são distribuídos em outro ZIP.
