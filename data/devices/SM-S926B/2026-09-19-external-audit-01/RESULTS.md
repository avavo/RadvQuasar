# Auditoria de referências externas para o port Xclipse 940 — 2026-09-19

## Conclusão

O fork `JimVulkan/radv-xclipse` é a melhor referência externa encontrada, mas
é um oráculo arquitetural para Xclipse 920, não uma base já compatível com o
940. O fork `mxxme-dev/radv-xclipse-patches` contém atalhos que invalidam a
prova de conclusão da GPU e não deve ser transplantado. Os dois relatórios
GPUInfo são perfis de software Windows; nenhum comprova a ISA ou o caminho
Android do Xclipse 940.

Nenhum código externo foi copiado. Os conceitos reutilizáveis foram aplicados
ao próximo experimento do Quasar e validados diretamente no SM-S926B:
[rebind de BO/descriptor](../2026-09-19-nir-resource-rebind-gpu-01/RESULTS.md).

## 1. JimVulkan/radv-xclipse

Auditado em `b14b8774b8b139a6f11f0948e499ab8cef663d14` (tag `v1.0.0`),
mudança principal `2c1bcb4ea3ffb16157d2fb55139c5c9e1edfa32e`, baseada em Mesa
26.2.1. O próprio projeto declara suporte testado somente no Galaxy S22 Ultra,
Xclipse 920; Xclipse 530 é experimental/quebrado e os outros modelos não são
compatíveis.

### Útil agora

- Separação explícita entre command processor/register map e shader
  core/descriptor encoding. No 920, o fork modela CP GFX10.3 com ISA e
  descritores GFX11. Essa separação é um bom desenho para o Quasar, mas os
  valores do 940 precisam de captura própria.
- Winsys e ciclo de vida: BO/VA, BO-list, IB cache, user-fence opcional,
  CACHESYNC, syncobj e logging. Os padrões de manter recursos residentes e só
  substituí-los depois de conclusão observável são diretamente aproveitáveis.
- Build Android com NDK r29, Meson e libdrm estático; coincide com o toolchain
  disponível e reduz trabalho de integração quando o backend restrito estiver
  pronto para ser encaixado em RADV.
- Pequenos pontos ACO/NIR mostram onde um alvo híbrido precisa separar ISA,
  exports, descriptors, sendmsg, hazards e local invocation IDs. Servem como
  checklist de testes, não como configuração pronta.
- Instrumentação e knobs reversíveis são úteis para experimentos A/B de MTYPE,
  user fence, heaps e shader/descriptor generation.

### Não reutilizar sem prova no 940

- A detecção conhece `chip_rev 0x00600201` (920) e `0x01300100` (530). O
  SM-S926B observado pelo Quasar é `0x02600200`, portanto cai como modelo
  desconhecido.
- Apesar disso, o fork ativa `gfx11_shader_core` para qualquer `pci_id 0x73a0`.
  Essa generalização é inadequada para o 940 até existir uma matriz de kernels
  nativos/ACO que a confirme.
- `ac_titan_kmap.h` usa o mapa M1 do Xclipse 530 e
  `radv_xclipse_ctxinit.h` vem de uma captura PAL num A55/Xclipse 530. O 940 usa
  o mapa M2 do kernel Samsung; esses arquivos não são substitutos.
- ASTC/ETC2, MSAA, export encoding e vários valores de descriptor foram medidos
  no 920. Podem orientar futuros sweeps, mas um formato incorreto pode causar
  GPU fault.

## 2. mxxme-dev/radv-xclipse-patches

Auditado em `d1b295e8c61c013c454e8015983a1d6b6df82bf2`, 16 commits sobre
Mesa 24.3.4.

O fork força todo dispositivo que não é GFX10.3 para `GFX10_3/CHIP_VANGOGH`
sem gate por `pci_id`; desativa waits e o chunk BO_HANDLES; força
`expired = 1` depois do poll da fence; e sinaliza syncobjs manualmente. Assim,
“submit chegou” ou “pipeline vivo” não demonstra execução/conclusão da GPU.

Uso permitido: inventário histórico de pontos onde RADV, libdrm e WSI falharam
em Termux/X11. Não usar como implementação de sincronização, detecção de ASIC,
residência ou prova de progresso.

## 3. Vulkan GPUInfo

### Report 51865

Enviado em 2026-09-18 no Windows x86_64. Expõe:

- nome `Wrapper(Samsung Xclipse 960 (RADV PHOENIX))`;
- `vendorID 0x144D`, `deviceID 0x73A0`, `INTEGRATED_GPU`;
- `driverName = Wrapper driver`, versão 26.2.99, API 1.3.359.

É útil como snapshot de identidade e como perfil de testes de API. O wrapper e
a plataforma Windows impedem tratá-lo como evidência de registradores, ISA,
firmware, kernel SGPU ou execução real no Xclipse 940.

### Listing “Samsung Xclipse 960 (RADV GFX1201)”

A listagem contém um único report, id 50676, enviado em 2026-08-04. Ele expõe
`vendorID 0x1002`, `deviceID 0x7550`, `DISCRETE_GPU`, `driverName = radv` e
`Mesa 26.2.0-devel`. Portanto é um RADV Windows/GFX1201 renomeado, não a
identidade do Xclipse 940 (`0x144D/0x73A0`, integrado).

Uso permitido: comparação de perfis Vulkan e geração de testes negativos. Não
usar para escolher `gfx_level`, descriptor encoding ou ISA do aparelho.

## Ordem prática para acelerar o desenvolvimento

1. Capturas Samsung + execução observável no SM-S926B + kernel M2 do s5e9945.
2. `JimVulkan/radv-xclipse` como mapa de subsistemas e fonte de hipóteses
   pequenas, sempre atrás de gates por modelo e experimentos A/B.
3. Mesa upstream para NIR, ACO, descriptors e ABI; portar somente depois que o
   contrato 940 correspondente estiver comprovado.
4. GPUInfo como perfil de API, nunca como prova física.
5. `mxxme-dev` apenas como histórico de falhas.

## Próximos alvos extraídos do fork do Jim

- Generalizar o descritor raw já provado para dois bindings, sem imagens.
- Capturar e comparar local invocation IDs em workgroups 2D/3D antes de decidir
  packing GFX10.3/GFX11.
- Montar uma matriz separada `cp_gfx`, `shader_isa`, `descriptor_gfx` e
  `register_map`, evitando um único `gfx_level` global.
- Só então tentar ACO; começar por kernels compute equivalentes aos golden
  emitters, com comparação byte a byte e execução controlada.
- Adiar contexto gráfico, ASTC/ETC2, MSAA e WSI até compute multi-binding e
  dimensões de dispatch estarem fechados.

## Fontes

- https://github.com/JimVulkan/radv-xclipse
- https://github.com/mxxme-dev/radv-xclipse-patches
- https://vulkan.gpuinfo.org/displayreport.php?id=51865
- https://vulkan.gpuinfo.org/displayreport.php?id=50676
- https://vulkan.gpuinfo.org/listreports.php?devicename=Samsung+Xclipse+960+(RADV+GFX1201)&platform=windows
