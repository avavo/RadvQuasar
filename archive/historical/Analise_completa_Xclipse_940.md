# Análise completa de `radv.zip`

## Resumo executivo

O arquivo `radv.zip` é um **pacote de evidências, diagnósticos e versões anteriores**, não um pacote único e limpo pronto para instalação. Ele contém três arquivos distribuíveis RADV/Xclipse já analisados, dois arquivos compactados de coleta arquitetural, relatórios obtidos diretamente de um dispositivo Android e uma cópia do relatório comparativo anterior.

A evidência confirma que o dispositivo analisado possui um nó DRM SGPU real em `/dev/dri/renderD128`, associado ao driver de kernel Samsung `sgpu`, com firmware SGPU `2.23.0`. Entretanto, o resumo Vulkan incluído no pacote mostra apenas **llvmpipe**, isto é, renderização por CPU. Portanto, o material comprova a existência e acessibilidade do SGPU no kernel, mas **não comprova que o RADV/Xclipse tenha sido carregado ou esteja funcionando como driver Vulkan de hardware**.

O ponto mais importante é uma inconsistência de identidade: os pacotes anteriores foram descritos como destinados ao Galaxy S24 `SM-S921B`, enquanto os diagnósticos incluídos em `radv.zip` identificam o aparelho como `SM-S721B`, com `DEVICE=r12s`, `PLATFORM=erd9945` e `HARDWARE=s5e9945`. Isso deve ser resolvido antes de tratar os binários como específicos para o mesmo aparelho.

## 1. Integridade e inventário

O SHA-256 do arquivo recebido é:

```text
50796926bc7f198d445258fa1bf18ac51cdaa09b384d6d3a77f55b66857f1e52  radv.zip
```

O ZIP foi testado integralmente com `unzip -t` e não apresentou erro de compressão. Ele contém **20 arquivos** no diretório `radv/`, totalizando aproximadamente **18 MB** descompactados no nível externo.

| Grupo | Quantidade | Observação |
|---|---:|---|
| Pacotes ZIP RADV/Xclipse | 3 | São cópias dos três pacotes comparados anteriormente |
| Arquivos TAR/TAR.GZ | 3 | Um pacote pequeno de evidências e um pacote de probe duplicado |
| Relatórios `.txt` | 12 | Incluem diagnósticos, símbolos, strings e saídas do Android |
| Relatório Markdown | 1 | Cópia da comparação anterior |
| Duplicatas exatas de texto | 2 pares | `sgpu_diagnostico.txt`/`-1` e `vkjson.txt`/`-1` |
| Duplicatas exatas de arquivo | 1 par | Os dois `arch_probe` TAR têm o mesmo SHA-256 |

Os dois arquivos `radv_xclipse940_arch_probe.tar.gz.tar` e `radv_xclipse940_arch_probe.tar.gz (1).tar` são byte a byte idênticos. O mesmo ocorre com `sgpu_diagnostico.txt` e `sgpu_diagnostico-1.txt`, e com `vkjson.txt` e `vkjson-1.txt`. Eles podem ser removidos de uma versão limpa sem perda de informação.

## 2. Conteúdo interno

O pacote externo contém os seguintes elementos relevantes:

| Arquivo ou grupo | Função identificada |
|---|---|
| `radv_xclipse_s24_package.zip` | Pacote completo com RADV, HAL, probes, scripts e configuração |
| `radv-xclipse940-eden-fixed.zip` | Pacote enxuto com runtime C++, biblioteca RADV e metadados |
| `RADV Xclipse Port.zip` | Protótipo inicial contendo `libvulkan_radeon_work.so` |
| `radv_xclipse940_arch_probe...tar` | Coleta de arquitetura, DRM, sysfs, módulos, símbolos e memória |
| `radv_xclipse.tar.gz.tar` | Coleta menor de dispositivo, nós DRM, módulos e renderização |
| `sgpu_diagnostico.txt` | Diagnóstico abrangente do kernel, DRM, nós de renderização e dmesg |
| `vulkan_summary.txt` | Saída resumida do `vulkaninfo` |
| `vkjson.txt` | Saída extensa em formato JSON/JSON-like do Vulkan |
| `qlqr nome.txt` | Símbolos ELF e dependências de bibliotecas de fornecedor |
| `libdrm_sgpu_symbols.txt` | Símbolos exportados relacionados a AMDGPU/SGPU |
| `Comparação_dos_três_pacotes.md` | Relatório anterior de comparação |

Os três ZIPs distribuíveis internos são exatamente os mesmos arquivos enviados anteriormente, conforme os hashes SHA-256 já observados. Assim, `radv.zip` não introduz uma nova compilação RADV; ele funciona principalmente como **contêiner de evidências e organização**.

## 3. Identidade do dispositivo e compatibilidade

O diagnóstico do sistema informa:

| Campo | Valor observado |
|---|---|
| Modelo Android | `SM-S721B` |
| Device | `r12s` |
| Plataforma | `erd9945` |
| Hardware | `s5e9945` |
| Kernel | `6.1.157-android14-11`, ARM64 |
| Nó SGPU | `/dev/dri/renderD128` |
| Driver do nó | `sgpu` |
| Nó gráfico de display | `/dev/dri/renderD129` |
| Driver do display | `exynos-drm` |
| Firmware SGPU | `2.23.0` |
| RTL/CL do SGPU | `0x0004ea15` |
| Compatibilidade device tree | `samsung-sgpu,samsung-sgpu` |

O relatório também registra `ro.hardware.vulkan=samsung`, `ro.hwui.use_vulkan=true` e `ro.sys.kernelmemory.gmr.vendor_plugin=sgpu`. Esses dados indicam uma pilha gráfica Samsung ativa no Android.

Há, contudo, uma divergência significativa com os metadados do pacote S24, que afirmam `SM-S921B / Exynos 2400`. O diagnóstico real menciona `SM-S721B`, não `SM-S921B`. Não é seguro concluir que ambos os identificadores representam o mesmo alvo; o pacote deveria declarar explicitamente o modelo suportado ou usar detecção dinâmica baseada no driver e no device tree.

## 4. Estado do kernel e DRM

A parte de baixo nível apresenta evidência consistente de que o driver SGPU está presente e operacional no kernel:

1. `/dev/dri/renderD128` existe e pode ser aberto.
2. O link sysfs de `renderD128` aponta para `22200000.sgpu`.
3. O driver associado é `/sys/bus/platform/drivers/sgpu`.
4. O teste registrado informa `OPEN renderD128: SUCCESS` e `FD: 3`.
5. O dispositivo expõe firmware, devfreq, device tree, BTF e vários eventos de tracing específicos do SGPU.
6. Os logs mostram alterações de frequência `MIN_REQUEST` e `MAX_REQUEST` do SGPU, compatíveis com atividade do driver.

Isso é uma validação importante do **ambiente de kernel**, mas não equivale à validação do usuário Vulkan. O acesso ao render node é necessário para o RADV, porém não prova que as estruturas DRM, BO, VA, command submission e sincronização exigidas pelo Mesa estejam compatíveis.

Também foi observado que `renderD129` pertence a `exynos-drm`. O pacote deve usar explicitamente `renderD128` quando pretende falar com o SGPU; selecionar o nó errado pode levar a falhas ou a resultados que parecem relacionados ao GPU, mas pertencem ao display compositor.

## 5. Resultado Vulkan

O arquivo `vulkan_summary.txt` é o principal alerta técnico. Ele informa:

| Campo | Resultado |
|---|---|
| Vulkan Instance Version | `1.4.361` |
| Device | `llvmpipe (LLVM 21.1.8, 128 bits)` |
| Device type | `PHYSICAL_DEVICE_TYPE_CPU` |
| Driver ID | `DRIVER_ID_MESA_LLVMPIPE` |
| Driver name | `llvmpipe` |
| Driver info | `Mesa 26.0.6 (LLVM 21.1.8)` |
| Device API | `1.4.335` |

Consequentemente, o arquivo fornecido **não demonstra que `libvulkan_radeon.so` está sendo carregado pelo sistema Android**. O `vulkaninfo` pode ter sido executado em um ambiente de usuário diferente, via loader alternativo, ou sem a injeção do driver RADV; mas, com os dados disponíveis, o resultado efetivo é CPU/llvmpipe.

O próximo teste decisivo deve executar o probe do pacote com o caminho explícito da biblioteca e registrar `LD_LIBRARY_PATH`, `VK_ICD_FILENAMES` ou mecanismo equivalente usado no ambiente Android. Sem esse teste, qualquer afirmação de funcionamento do RADV em hardware seria prematura.

## 6. Bibliotecas e ABI observada

Os relatórios de símbolos mostram que a pilha de fornecedor expõe:

- `libdrm_sgpu.so` com símbolos `amdgpu_*` e `sgpu_*` para buffer objects, virtual address, command submission, fences, semáforos, syncobjs, queries e memória.
- `/vendor/lib64/hw/vulkan.samsung.so` com símbolos Vulkan, incluindo `vkEnumeratePhysicalDevices`.
- Dependências em `libdrm.so`, bibliotecas Android e componentes de fornecedor.
- Strings específicas como `Samsung Xclipse`, `amdgpu_query_gpu_info_init`, `sgpu_query_sw_info` e `amdgpu_cs_submit`.

Isso sustenta a hipótese de que o SGPU fornece uma ABI com aparência AMDGPU adaptada pela Samsung. Entretanto, símbolos e strings exportados **não garantem compatibilidade binária completa** com o Mesa RADV. Ainda é necessário validar estruturas, ioctl numbers, alinhamentos, flags de memória, semântica de fences/syncobj e formato de command submission.

## 7. Pacotes RADV incorporados

### `RADV Xclipse Port.zip`

É o protótipo inicial. Contém apenas `libvulkan_radeon_work.so` e `meta.json`. A biblioteca possui SHA-256 `c5b6f872ffaf97235a464ecfe43a9291c34a7b9ba7f163a20c84e7e850ed9255` e não é igual à biblioteca RADV dos pacotes posteriores.

### `radv_xclipse_s24_package.zip`

É o pacote de desenvolvimento e diagnóstico mais completo. Inclui `libvulkan_radeon.so`, `libc++_shared.so`, `vulkan.radv_eden.so`, probes executáveis, scripts, README, checksums, configuração e metadados. É o pacote adequado para investigação porque contém as ferramentas necessárias para descobrir em qual etapa o carregamento ou a submissão falha.

Há um problema de empacotamento: os caminhos internos aparecem com barras invertidas, como `lib\\libvulkan_radeon.so` e `scripts\\verify.sh`. Em Linux/Android, isso pode gerar nomes literais com `\\` em vez de diretórios, dependendo do extrator. O pacote deve ser reempacotado com separadores `/`.

### `radv-xclipse940-eden-fixed.zip`

É uma versão mínima. Seus arquivos `libvulkan_radeon.so` e `libc++_shared.so` são byte a byte idênticos aos do pacote S24 completo. Ele omite probes, scripts, README, checksums, HAL separado e configuração. É útil para distribuição, mas insuficiente para diagnóstico.

## 8. Arquivos de probe arquitetural

O pacote `xclipse940_arch_probe` reúne evidências de `/dev/dri`, sysfs, device tree, módulos, memória/VM, símbolos e strings. Ele contém boa evidência de que o alvo usa Samsung SGPU e de que existe uma camada de usuário com vocabulário AMDGPU/SGPU.

Por outro lado, alguns arquivos são apenas scripts ou templates de comandos, não resultados efetivos. Em particular, `dmesg_gpu.txt` não contém uma coleta substantiva de dmesg, e `vulkan_key_fields.txt` registra `vkjson unavailable`. Portanto, esses arquivos não devem ser tratados como prova de execução bem-sucedida.

## 9. Problemas encontrados

| Severidade | Problema | Consequência |
|---|---|---|
| Alta | O Vulkan resumido detecta apenas llvmpipe | Não há prova de aceleração RADV no hardware |
| Alta | Divergência `SM-S721B` versus `SM-S921B` | O binário pode estar sendo testado em alvo diferente do declarado |
| Alta | Pacote S24 usa barras invertidas nos caminhos | Instalação pode criar layout incorreto |
| Média | Arquivos duplicados no contêiner | Aumentam o tamanho e confundem a origem das evidências |
| Média | Há arquivos que são apenas comandos/templates | Podem ser interpretados erroneamente como resultados reais |
| Média | Ausência de um resultado explícito do `vk_radv_probe` | Não é possível localizar a primeira falha no caminho RADV |
| Média | Ausência de uma política clara de seleção ICD | O loader pode continuar escolhendo Samsung Vulkan ou llvmpipe |
| Baixa | `product_name`, `product_number` e `serial_number` aparecem vazios | Identificação deve usar device tree, modelo e driver |

## 10. Conclusão técnica

`radv.zip` é valioso como **dossiê de diagnóstico**, pois reúne a confirmação do SGPU no kernel, o mapeamento dos nós DRM, o firmware, símbolos de ABI e os binários RADV. A parte mais forte do material é a prova de que `renderD128` existe, é controlado pelo driver `sgpu` e pode ser aberto.

A parte ainda não comprovada é a integração completa do RADV com esse SGPU. O único resumo Vulkan incluído aponta para llvmpipe, e não para Xclipse/RADV. Assim, a conclusão correta é: **o kernel SGPU parece funcional e acessível, mas o RADV experimental ainda não está demonstrado como carregado e operacional em hardware neste conjunto de evidências**.

## 11. Recomendações práticas

A prioridade é corrigir o empacotamento e repetir o teste no aparelho correto. O pacote deve ser refeito com caminhos POSIX, mantendo uma versão de desenvolvimento com probes e scripts. O `meta.json` deve declarar o modelo observado ou uma lista de alvos compatíveis, em vez de assumir automaticamente `SM-S921B`.

Em seguida, deve-se executar o `vk_radv_probe` contra `renderD128`, registrar o loader Vulkan efetivamente utilizado e salvar a saída completa, incluindo retorno de cada etapa: abertura DRM, inicialização amdgpu/SGPU, consulta de GPU, criação de BO, mapeamento CPU, criação de contexto, command buffer, fence e submissão. O teste deve começar com o submit gate desativado e somente depois avaliar submissão real.

Finalmente, é necessário comparar o resultado do probe com o `vulkaninfo` executado usando explicitamente o ICD RADV. Um resultado válido deve identificar um dispositivo Samsung Xclipse/RADV ou equivalente, e não `llvmpipe`. Enquanto isso não ocorrer, o pacote deve ser classificado como **experimental, não validado para uso diário e potencialmente incompatível com o modelo testado**.

## Referências internas analisadas

1. `radv/sgpu_diagnostico.txt`
2. `radv/vulkan_summary.txt`
3. `radv/radv_xclipse940_arch_probe.tar.gz.tar`
4. `radv/radv_xclipse_s24_package.zip`
5. `radv/radv-xclipse940-eden-fixed.zip`
6. `radv/RADV Xclipse Port.zip`
7. `radv/qlqr nome.txt`
8. `radv/libdrm_sgpu_symbols.txt`
9. `radv/libdrm_sgpu_strings.txt`
10. `radv/Comparação_dos_três_pacotes.md`
