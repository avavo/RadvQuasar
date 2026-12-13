# RDR1 no BannerHub: investigação e correção

Capturas de 13/12/2026 no Galaxy SM-S926B, BannerHub 3.8.1, Proton 11
arm64x, FEX 20261109 e VKD3D 2.12. O RDR1 iniciou com o RADV do Jim t28 e
chegou à compilação de shaders. A origem exata do commit 0b4b294 não foi
encontrada; a comparação com o HEAD 1fb017b do repositório radv-xclipse é uma
referência próxima, não a fonte exata daquele binário.

## Falha e comparação

As primeiras versões Quasar criavam o dispositivo Vulkan e a swapchain, mas
fechavam ou paravam antes da abertura. Desativar `VK_KHR_present_wait`, ADPF,
residência de host pointers ou descriptor buffer não resolveu as tentativas
anteriores. O backtrace chegou a mostrar uma espera em
`DRM_IOCTL_SYNCOBJ_WAIT`, mas não identificou o produtor nem a causa daquele
syncobj.

A comparação com o RADV do Jim encontrou três divergências relevantes para o
Xclipse 940, PCI ID `0x73a0`:

- O Quasar criava uma fila SDMA privada para cópias WSI; o kernel do aparelho
  não aceita esse anel. O caminho agora mantém as cópias na fila gráfica.
- O Quasar emitia o chunk de user fence, que pode exigir alocação e bind de BO
  no GART durante o submit. Esse chunk agora fica desativado nesse PCI ID.
- O header WSI habilitava a enumeração de plataformas desktop em builds
  Android. A condição agora habilita essas plataformas apenas quando são
  explicitamente selecionadas; `VK_EXT_headless_surface` continua anunciado
  no Android.

## Resultado no aparelho

O build de depuração Quasar 0.4.9Q, sem camada externa, avançou da tela
“PRÉ-COMPILANDO SHADERS…” para a política de privacidade do RDR1. O processo
Wine permaneceu ativo e a swapchain foi recriada. O log ainda registrou
`Present()` lento durante a compilação, mas o jogo avançou além do ponto em que
as tentativas anteriores paravam.

O pacote de release 0.4.9S foi recompilado com essas mudanças, com ThinLTO e
otimização release. O ZIP contém somente `meta.json` e `vulkan.quasar.so` e
passou a verificação de integridade. O pacote S ainda não foi instalado no
aparelho; o resultado visual descrito acima é do build Q de depuração.

Temperaturas registradas durante a captura foram 90 °C e depois 83 °C no
overlay. O teste não foi interrompido por temperatura. Nenhum controle térmico
do Android ou do kernel foi alterado.

## Entrega

O perfil atual usa diretamente o RADV do Quasar. `QUASAR_BCN=1` mantém a
política BCn padrão; `QUASAR_RAM=1` e `QUASAR_ASTC_12=1` são opções separadas e
desligadas por padrão. `QUASAR_RAM` não ativa ASTC 12×12 sozinho.

O release 0.4.9S e os hashes do build estão em
[`quasar/radv-integration/vendored-mesa-v049s`](../../quasar/radv-integration/vendored-mesa-v049s/build-validation.json).
