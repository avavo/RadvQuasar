# Perfil ativo MAGELLAN 940

Base oficial Mesa 26.3.0-devel: `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`. `quasar-magellan.patch` é a entrada consolidada; `profile.json` fixa seu hash e os 121 arquivos finais. Não reaplicar 0001–0057 sobre este perfil.

## Escopo e proveniência

Somente Xclipse 940 / MAGELLAN é reconhecida. Identidades SGPU desconhecidas são recusadas. Foram retirados os modelos 530/540/550/920/950/960, CHIP_TITAN, a inicialização exclusiva 530, o gate experimental Titan e o mapa legado KMAP0–2.

O mapa MGFX2 compartilhado, derivado de JimVulkan e dos offsets do kernel, permanece em `ac_mgfx2_kmap.h` com o copyright/licença originais. Um helper Quasar menor, `ac_mgfx2_regmap.h`, substitui o antigo regmap e o scaffold Magellan vazio. 49.152 offsets e 1.024 decisões de supressão são idênticos ao default anterior. Estado inicial 940 preservado; o perfil físico já validado continua baseado em VANGOGH. Mesa/ACO/SGPU compartilhados permanecem porque são necessários à 940.

Não é uma reescrita completa de Mesa nem uma troca cosmética de autoria. Histórico preservado para bisseção, com licenças. [Estrutura](../../../docs/repository-layout.md).

## Compilação, cache e memória

Os helpers próprios `radv_magellan_compile.h` e `radv_magellan_budget.h` estão incorporados no patch e mantidos aqui para seus testes diretos. ACO tem gate de até três compilações simultâneas na classe até 9 GiB físicos e quatro acima, mantendo CPUs disponíveis quando há poucos cores. Não altera os passes de otimização ou o ISA produzido. Profiling CPU por decode/submit fica desligado por padrão.

MemAvailable passa a ser um pool compartilhado entre todos os heaps, com reserva de 1 GiB na classe de 8 GB e 512 MiB acima. Consulta cacheada por 500 ms e protegida por mutex; zero disponível continua sendo zero. Tamanhos dos heaps e pisos das alocações existentes preservados. Budget é informação para o aplicativo, não teto rígido de memória. Pipeline cache interno já usa referências fracas; o cache persistente é mantido.

| Controle opcional | Default |
| --- | --- |
| RADV_XCLIPSE_COMPILE_JOBS | 3 ou 4 conforme RAM; 0 desliga gate |
| RADV_XCLIPSE_MEMORY_RESERVE_MB | 1024 ou 512 conforme RAM |
| RADV_XCLIPSE_CPU_PROFILE | desligado; 1 liga diagnóstico |

Esses controles não invalidam a identidade do shader cache. Nenhum deles é necessário para usar o perfil.

## BCn e Wrapper

BC1–BC3 ficam nativos. BC4 fica R8 exato; ASTC 4×4 não reduz seu storage amostrado e pode degradar máscaras. BC5 UNORM/BC7 2D usam ASTC 4×4; signed e BC6H usam fallback, mantendo HDR. ASTC LDR não substitui BC6H HDR. ASTC 4×4 dobraria o storage amostrado de BC1, sem economizar em BC2/BC3; não foi aplicado a esses formatos nativos.

No Wrapper que emula BCn, manter `DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0` para evitar emulação duplicada. Não é necessário forçar BC7_ASTC ou DRIVER_ID: defaults cuidam disso. O wrapper maior fornecido exige também `WRAPPER_ASTC_8x8=0`; essa exigência externa continua. O ICD não modifica APK, wrapper ou libbcn_layer.

[Build](../../BUILDING.md) · [Validação e limites](../../../docs/investigations/magellan-review-20261011.md) · [GPUinfo](https://vulkan.gpuinfo.org/displayreport.php?id=52457)
