# Xclipse 540, 530 e 920 — revisão dos resultados FauxVkTest

## Evidência disponível

As capturas mostram uma comparação entre o driver do sistema e o Quasar no
Galaxy A56, além de uma comparação com o RADV do JimVulkan. Elas apresentam
resultados diferentes para `shaderInt16` e `tessellationShader` entre as
comparações. Não há relatório bruto com versões, parâmetros ou etapas de
falha para estabelecer que sejam a mesma execução. Nenhum dispositivo foi
acessado nesta revisão.

No A55 com Xclipse 530 e no S22/S23 FE com Exynos 2200 e Xclipse 920, a
identificação abaixo é uma análise do código compartilhado. As capturas não
comprovam a ocorrência das falhas nesses aparelhos. Modelos com Snapdragon
não usam esses caminhos.

## Alterações

| Área | Tratamento |
| --- | --- |
| `compat.nested_map` | Mantém a contagem de mapeamentos na 530, 540 e 920 também. O mapeamento só é liberado no último unmap. Mapeamentos aninhados ficam fora do uso válido do Vulkan e são tratados por compatibilidade. |
| `core.compute_big_stack`, `stress.scratch_per_batch` | A 540 passa a inicializar FLAT_SCRATCH no shader quando usa ISA híbrida, seguindo o caminho do Jim. A 920 mantém a inicialização existente. A 530 e a 940 mantêm a política de base fornecida pelo processador de comandos. A relação com os resultados do teste ainda precisa de validação em GPU. |
| `tessellationShader` | A 540 passa a usar a política de cargas coerentes com DLC para shaders internos e de avaliação de tesselação, junto à 530 e à 920. Essa política evita leituras obsoletas de dados offchip em caminhos pertinentes. |
| Mesh e task shaders | O bloqueio por firmware de contagem zero passa a usar a proteção de pacotes existente nas quatro Xclipse reconhecidas. A disponibilidade ainda depende de NGG, fila compute e ACO. A 940 continua sem task shaders. |
| `mem.image_padding` | A causa do aviso não pode ser localizada pela captura. As sondas de requisitos de memória e de cópia de imagens devem ser executadas com o mesmo formato, dimensões e uso do teste original. Nenhum tamanho de alocação foi alterado por suposição. |
| `shaderInt16` | O recurso continua anunciado. As duas capturas mostram resultados distintos. Não há shader ou saída esperada para identificar a operação incorreta. A validação de ALU em GPU permanece pendente. |

## Comparação das extensões

A coluna do sistema usa somente o que é visível nas capturas. A comparação com
JimVulkan usa a árvore da revisão 1fb017b. A presença em código é condicional
ao hardware e à configuração do driver.

| Extensão | Quasar anterior | JimVulkan 1fb017b | Stock A56 |
| --- | --- | --- | --- |
| AMD_gpa_interface | Somente 940 | Sem anúncio no RADV | Não consta na captura |
| AMD_shader_fragment_mask | FMASK ou 940 | Com FMASK | Não consta na captura |
| AMD_shader_info | Somente 940 | Sem anúncio no RADV | Não consta na captura |
| ANDROID_external_format_resolve | Sem suporte | Sem anúncio no RADV | Não consta na captura |
| EXT_frame_boundary | Somente 940 | Sem anúncio no RADV | Não consta na captura |
| EXT_mesh_shader | Condicional | Condicional | Não consta na captura |
| KHR_shared_presentable_image | Sem suporte | Sem anúncio no RADV | Não consta na captura |
| SEC_amigo_profiling | Somente 940 | Sem anúncio no RADV | Não consta na captura |

## Extensões

| Extensão | Estado nesta árvore |
| --- | --- |
| `VK_AMD_gpa_interface` | Disponível nas Xclipse reconhecidas com a implementação de timestamps existente. Contadores de desempenho, streaming, SQTT e mudança de clocks não são anunciados. |
| `VK_AMD_shader_fragment_mask` | Caminho de máscara identidade estendido às quatro Xclipse quando o FMASK está desativado. Com FMASK, permanece o caminho de descritor existente. |
| `VK_AMD_shader_info` | Disponível nas quatro Xclipse usando a consulta de executáveis de pipeline existente. |
| `VK_EXT_frame_boundary` | Aceita os marcadores de frame. A especificação permite ignorá-los quando não há ferramenta consumidora. |
| `VK_SEC_amigo_profiling` | Aceita a dica de perfil nas quatro Xclipse. O driver não controla o escalonador proprietário. |
| `VK_EXT_mesh_shader` | Condições de hardware e software preservadas. O caminho de contagem zero foi estendido e testado com pacotes simulados em host. |
| `VK_ANDROID_external_format_resolve` | Continua indisponível. Exige resolução para formatos externos de AHardwareBuffer e informações reais de formato. |
| `VK_KHR_shared_presentable_image` | Continua indisponível. Exige modos de apresentação compartilhada e integração WSI. A propriedade Android `sharedImage` é uma interface separada. |

A lista de extensões pode variar conforme o ICD, o loader e o wrapper. A
presença de uma extensão não comprova os resultados de renderização.

## Verificações

- `python quasar/scripts/test-xclipse-policy-host.py` verifica as políticas de
  mapeamento e scratch e simula os pacotes indiretos com contagem zero,
  predicação e múltiplas views para as quatro Xclipse.
- `python quasar/scripts/mesa-source.py` verifica os hashes da árvore fixada.
- `python quasar/scripts/verify-pgo-training.py --profile quasar/pgo/940/quasar-940.profdata --report quasar/pgo/940/training.json --source-profile quasar/radv-integration/vendored-mesa-v051/source.json`
  verifica o perfil e o registro de reutilização.
- A compilação Android usa ThinLTO e o PGO anterior da 940. O novo código não
  foi treinado em hardware. O registro em `quasar/pgo/940/compatibility.json`
  limita a reutilização a este hash de fonte e ao perfil original.

Para validação posterior, os testes existentes incluem
`vk-geom-probe` para tesselação e scratch de fragmentos,
`vk-image-requirements-probe` e `vk-image-memory-probe` para requisitos e
cópias, além de `vk-mesh-task-probe` para mesh/task. Os testes de CPU em host
não reproduzem uma falha de GPU.

## Referências

- [RADV do JimVulkan, revisão 1fb017b](https://github.com/JimVulkan/radv-xclipse/commit/1fb017bd6fd0509b82f08463b89b53d05409b35f)
- [Especificação de resolução de formato externo](https://docs.vulkan.org/refpages/latest/refpages/source/VK_ANDROID_external_format_resolve.html)
- [Especificação de imagem compartilhada](https://docs.vulkan.org/refpages/latest/refpages/source/VK_KHR_shared_presentable_image.html)
