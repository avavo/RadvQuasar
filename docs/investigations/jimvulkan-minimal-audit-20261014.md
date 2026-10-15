# Auditoria do código derivado de JimVulkan — 14/10/2026

Atualização posterior: a [limpeza foi implementada no perfil Minimal](../../quasar/radv-integration/magellan-quasar4-minimal/README.md). Build, replay, testes host e 49 controles nativos no SM-S926B passaram; o driver ficou 869.056 bytes menor. As comparações BC1–BC3 com Samsung e da opção ASTC com Paridade preservaram os pixels, sem incremento dos contadores de erro. [Evidência GPU](../../reports/audits/jimvulkan-cleanup-20261014/public/gpu/validation.json). Jogos e CTS não foram testados. O restante deste documento preserva os achados sobre o hash Paridade anterior.

**O perfil Paridade auditado ainda não estava no mínimo.** Os caminhos dos outros modelos Xclipse foram retirados, mas restaram código sem chamadas, dados de transcodificadores que o roteamento atual não seleciona e instrumentação de diagnóstico com custo mesmo quando desligada. A auditoria identifica candidatos concretos à limpeza; sua implementação posterior está documentada no perfil Minimal.

A maior sobra medida no ELF é **869.108 bytes, aproximadamente 848,7 KiB**, em cinco símbolos dos caminhos antigos BC4→BC3, BC5→EAC e BC7→BC3. Isso corresponde a **4,705%** dos 18.471.488 bytes do driver entregue. É tamanho dos dados presentes no ELF; uma nova linkedição é necessária para medir a redução final do arquivo. Esses números não representam economia de RAM residente, tamanho de ZIP ou ganho de FPS.

O escopo é a série de 23 patches do [perfil Paridade](../../quasar/radv-integration/magellan-quasar4-parity/profile.json), sobre Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`. Foram examinados os 154 arquivos fixados pelo manifest, as referências no fonte materializado, o banco de comandos de compilação e o ELF correspondente ao pacote. A busca de modelos retirados empregou os identificadores específicos de Xclipse; números iguais em código AMD genérico não foram classificados como suporte a outro modelo.

O fonte materializado fica em `%TEMP%/quasar-external-refs/mesa263-quasar4-parity-20261014`; a build correspondente, em `%TEMP%/quasar-external-refs/build-mesa263-quasar4-parity-20261014`. A comparação é com a base e a entrega fixadas localmente. Não houve comparação com uma nova revisão remota de JimVulkan.

| Verificação realizada nesta auditoria | Resultado |
| --- | --- |
| Commit Mesa do fonte materializado | Igual à base fixada |
| Hashes dos patches | 23/23 iguais ao manifest |
| Hashes LF dos arquivos finais do perfil | 154/154 iguais ao manifest |
| Inputs externos Quasar registrados pela build | 39/39 iguais |
| Replay integral dos 23 patches, com comparação ao fonte | PASS |
| Hash do ELF sem strip | `28fb074c259d9ecd16669f1239afe2f6dc15ec599a70ae4082559c41b4d818c4`, igual à build registrada |
| Hash do driver entregue | `9ee251468de4fceda84a086a39ef7c2ec4afda0f8d57bce310132bcc3e7d44c5`, igual ao pacote |
| Análise de sintaxe dos C/C++ alterados e presentes no banco de compilação | 86/86 sem erros, com os flags Android reais e avisos de unused reativados |
| Identificadores 530/540/550/920/950/960, CHIP_TITAN e mapas legados nos arquivos do manifest | Zero ocorrências |

O banco contém 790 comandos; os 86 acima são os arquivos C/C++ cobertos pelo perfil. Foram emitidos 70 diagnósticos de unused, incluindo repetições de headers e código Mesa condicionado à configuração. Esses 70 avisos não são 70 defeitos nem 70 trechos atribuíveis a JimVulkan. Headers, GLSL, arquivos gerados e módulos Mesa sem alteração não receberam uma análise individual de sintaxe nesta rodada. Os inputs externos tiveram seus hashes conferidos. Não houve nova execução de GPU, jogos ou CTS.

Evidências: [inventário](../../reports/audits/jimvulkan-minimal-20261014/public/inventory.json), [replay](../../reports/audits/jimvulkan-minimal-20261014/public/source-replay.json), [referências](../../reports/audits/jimvulkan-minimal-20261014/public/references.json) e [símbolos medidos](../../reports/audits/jimvulkan-minimal-20261014/symbols.txt).

**Achado 1 — transcodificadores antigos sem rota válida no perfil atual. Prioridade P2.**

`radv_bc_emulation_format`, em `radv_formats.c:305`, seleciona R8/RG8/RGBA8 para BC4/5/7 e RGBA16F para BC6H. `radv_bc_target_format`, em `radv_formats.c:331`, acrescenta ASTC 4×4 para BC5/BC7 quando habilitado e aplicável. Nenhuma das duas funções retorna BC3 ou EAC como representação interna de um BC emulado.

`radv_image_get_plane_format`, em `radv_image.c:609`, usa esse roteamento para o plano interno. `radv_meta_decode_bc`, em `meta/radv_meta_bc_decode.c:614`, escolhe a variante a partir desse plano, não de um formato arbitrário fornecido pelo aplicativo. Os três locais de chamada estão em `radv_meta_copy.c:401`, `:471` e `:1024`. Portanto, para as rotas válidas examinadas, `BC_VARIANT_U32X4`, `BC_VARIANT_EAC` e `BC_VARIANT_BC3` não são selecionadas. Essa é uma conclusão da cadeia de chamadas e criação do plano; não depende apenas da ausência de uma chamada textual.

Apesar disso, o Meson gera os sete shaders e o dispatcher mantém as três variantes antigas. A linkedição conserva seus arrays e as duas tabelas EAC:

| Símbolo presente no ELF | Bytes | Caminho |
| --- | ---: | --- |
| `eac_lut` | 262.144 | BC5→EAC |
| `eac_remap` | 524.288 | BC5→EAC |
| `bc_decoder_eac_spv` | 20.852 | BC5→EAC |
| `bc_decoder_u32x4_spv` | 12.976 | BC4→BC3 |
| `bc_decoder_bc3_spv` | 48.848 | BC7→BC3 |
| Total | **869.108** | |

`eac_lut.h` também ocupa **2.262.274 bytes LF e 24.604 linhas** no fonte. Seu BO de 768 KiB é criado somente na variante EAC; a presença das tabelas no ELF não significa que esse BO esteja sendo alocado no uso normal. Esse BO deve ser distinguido do buffer de estatísticas do achado seguinte.

A limpeza deve retirar conjuntamente os casos no dispatcher, os shaders gerados no Meson, as seções GLSL exclusivas, a LUT, a inicialização/destruição do BO EAC e os campos associados. UNORM8, SNORM8 e F16 continuam necessários ao fallback atual. ASTC continua necessário para preservar a opção já oferecida pelo perfil. A retirada exige uma nova build e regressão de uploads, cópias, formatos signed/HDR, mips e arrays, com ASTC ligado e desligado. Não deve reaproveitar o PASS do hash antigo como validação do novo.

**Achado 2 — buffer de estatísticas alocado com diagnóstico desligado. Prioridade P2.**

`get_pipeline` especializa `bc_statistics` de acordo com o nível de log (`radv_meta_bc_decode.c:401`). Com log desligado, o shader não executa o censo. Porém `radv_meta_decode_bc:639` chama `bc_hist_init` incondicionalmente; `BC_HIST_BYTES`, em `:542`, vale `4096 + 1024 × 64 × 4 = 266.240` bytes, **260 KiB**. A primeira decodificação BC de cada `VkDevice` solicita esse BO, mapeia e zera o buffer mesmo com log desligado.

O layout também declara o binding da LUT EAC para todas as variantes e usa o buffer de estatísticas como endereço substituto (`:347` e `:739`). Remover só a alocação pode deixar descritores sem backing; é necessário simplificar os bindings junto com a remoção do EAC ou oferecer um backing mínimo válido para o modo sem estatísticas.

Outra sobra pequena está em `get_pipeline:481`: as duas leituras de relógio da compilação BC acontecem antes de `radv_cpushare_add` verificar o controle de profiling. Isso ocorre na criação do pipeline meta, não a cada draw. A auditoria não quantificou seu tempo no aparelho.

Essas partes são diagnóstico ativo opcional com custo residual; não são código completamente morto. A mudança deve preservar um modo de diagnóstico que ainda possa ser habilitado e conferir descritores, especialização e troca do nível de log.

**Achado 3 — sete helpers sem chamadas e estado remanescente. Prioridade P3.**

Os avisos do compilador, a busca de referências e a inspeção do ELF concordam para os sete helpers abaixo. Eles não têm chamadas no fonte examinado e não aparecem como funções no ELF final. Sua remoção simplifica o fonte; a maior parte do código dessas funções já é eliminada pelo compilador.

| Helper | Arquivo e linha do fonte final | Sobra relacionada |
| --- | --- | --- |
| `radv_xclipse_ib_cache_get` | `winsys/amdgpu/radv_amdgpu_cs.c:227` | Cache IB sem consumidor |
| `radv_xclipse_ib_cache_put` | `winsys/amdgpu/radv_amdgpu_cs.c:249` | Cache IB sem produtor |
| `radv_bc4_on_bc3_swizzle` | `radv_image_view.c:536` | `bc4_on_bc3` é escrito e nunca lido |
| `radv_xclipse_prologue_size` | `radv_shader.c:2854` | Array do prólogo capturado no A55 e controle sem efeito nesse caminho |
| `radv_xclipse_flag` | `radv_physical_device.c:81` | Helper antigo de leitura env/property |
| `radv_xclipse_allows_clear_state` | `radv_queue.c:686` | A emissão atual usa `has_clear_state` diretamente |
| `radv_xclipse_mtype` | `winsys/amdgpu/radv_amdgpu_bo.c:182` | Leitura antiga de MTYPE sem consumidor |

O `ib_cache` ainda existe no winsys, com 64 entradas, mutex e contadores. O mutex é inicializado; o teardown percorre `count` e o destrói. As únicas funções que incrementariam `count` ou guardariam BOs são os helpers sem chamadas. Pode-se retirar esse estado e seu lifecycle junto com as funções. Não se recomenda ativar o cache antigo como solução: isso seria uma mudança de lifetime de BO, distinta da limpeza.

Esses helpers já estavam no overlay histórico `0001-xclipse940-quasar.patch`, e suas definições foram carregadas para `quasar-magellan.patch`. Isso estabelece a proveniência do resíduo no overlay, mas não atribui autoria exclusiva a alguém em arquivos Mesa mistos. As funções de debug/LLVM e outras funções Mesa apontadas pelos avisos não foram adicionadas automaticamente à lista de remoção: configurações diferentes podem utilizá-las.

Logs: [Hash do registro local: IB](../../reports/audits/jimvulkan-minimal-20261014/public/log-index.json), [Hash do registro local: views](../../reports/audits/jimvulkan-minimal-20261014/public/log-index.json), [Hash do registro local: shaders](../../reports/audits/jimvulkan-minimal-20261014/public/log-index.json), [Hash do registro local: identidade](../../reports/audits/jimvulkan-minimal-20261014/public/log-index.json), [Hash do registro local: filas](../../reports/audits/jimvulkan-minimal-20261014/public/log-index.json) e [Hash do registro local: BO](../../reports/audits/jimvulkan-minimal-20261014/public/log-index.json).

**Achado 4 — cache MMR sem preenchimento e API sem implementação. Prioridade P3.**

`ac_linux_drm.c:614` declara `ac_mmr_cache[16]`, inicialmente zerado. Todas as referências ao array são consultas; não há escrita de entradas nem de `valid`. O ramo de cache nunca pode dar hit. O compilador elimina o array e a busca, mas mantém `ac_mmr_cache_lock` e operações de lock/unlock em `ac_drm_read_mm_registers` para consultas de até 32 palavras. O disassembly confirma que a sincronização permanece antes do ioctl. Não foi medido seu custo no aparelho.

A limpeza adequada é retirar o cache incompleto e o lock, preservando a leitura real de registradores pelo ioctl. Completar o cache seria outra mudança e exigiria tratar identificação do dispositivo, reset e validade dos registradores.

`ac_linux_drm.h:410` ainda declara `ac_drm_dump_gpu_status`. Não há implementação, chamada ou símbolo correspondente no ELF. A declaração pode ser retirada; não explica redução de tamanho do binário.

**Dependências que permanecem justificadas.**

| Parte retida | Evidência de uso e consequência de retirar |
| --- | --- |
| `ac_mgfx2_kmap.h` e fachada `ac_mgfx2_regmap.h` | Usadas pela emissão/remapeamento de registradores em common/PM4 e RADV. O mapa contém offsets necessários à 940; não é suporte exclusivo a TITAN apenas por ter origem compartilhada. |
| Adaptação SGPU no DRM/winsys | O driver usa os caminhos de memória, VA, syncobj e submissão do kernel Samsung. Retirar a adaptação quebra a interface com o dispositivo. |
| Distinção entre CP, descritores e ISA no RADV/ACO | O port usa CP GFX10.3 com descritores e ISA de outra geração. Há consumidores no compilador e na emissão de estado; não é possível substituir isso por um nome de GPU. |
| Decodificação BC UNORM8/SNORM8/F16 | Sustenta BC4–BC7 exportados no perfil atual, incluindo signed e HDR. |
| Transcodificação ASTC | Opcional, mas ainda selecionável pelo roteamento. Retirar elimina funcionalidade oferecida e requer decidir um perfil com escopo menor. |
| Passes NIR de passthrough GS, viewport mask e viewport swizzle | Há chamadas em `radv_shader.c:664` e `radv_pipeline_graphics.c:2669/:2705`, e símbolos no ELF. Parte desses caminhos sustenta extensões anunciadas; não são sobras sem chamadas. |
| Logging e `vk_xclipse_perf` | Diagnósticos com chamadas reais. Podem receber uma opção de build para uma edição enxuta, preservando a edição de diagnóstico; não são necessários a todo fluxo comum, mas também não são mortos. |

O inventário encontrou **13 arquivos do manifest com aviso explícito `Copyright 2026 JimVulkan`**, todos com SPDX MIT preservado. Esses arquivos somam 27.883 linhas e 2.394.538 bytes LF, incluindo a tabela EAC. Isso mede arquivos completos que contêm o aviso, não a contribuição exclusiva do autor. As adaptações em arquivos AMD/Mesa mistos não podem ser contadas como código próprio nem como código exclusivamente JimVulkan por uma busca de nomes. [Inventário de avisos](../../reports/audits/jimvulkan-minimal-20261014/public/copyright-files.json).

Uma ordem concreta de trabalho é retirar primeiro os helpers e declarações sem uso; em seguida remover os três carriers antigos e suas tabelas; depois separar os recursos de diagnóstico. Cada etapa deve gerar um delta novo sobre a série fixada, atualizar o manifest, reproduzir o fonte e compilar. A remoção dos carriers exige regressão BC por um novo hash. A retirada de estado no winsys e do lock MMR exige controles de inicialização, alocação e submissão. O mapa MGFX2, o contrato SGPU, as correções do compilador e os decoders ainda selecionados precisam permanecer enquanto essas capacidades forem oferecidas.

A inspeção demonstra sobras concretas, mas não é uma prova matemática de minimalidade de toda a pilha Mesa/RADV/ACO nem uma auditoria completa de correção Vulkan. Nenhuma economia de FPS foi inferida a partir da redução potencial de código.

O [script de auditoria](../../quasar/scripts/audit-jimvulkan-footprint.py) reproduz os hashes, inventários, referências, tamanhos de símbolos e análise de sintaxe sem alterar o fonte ou os objetos de build:

```powershell
$auditPython = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
& $auditPython quasar/scripts/audit-jimvulkan-footprint.py `
  "$env:TEMP/quasar-external-refs/mesa263-quasar4-parity-20261014" `
  "$env:TEMP/quasar-external-refs/build-mesa263-quasar4-parity-20261014" `
  reports/audits/jimvulkan-minimal-20261014 `
  --llvm-bin "$env:USERPROFILE/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin" `
  --all-warnings
```

O replay independente foi executado com `prepare-quasar4-parity.py SOURCE OUTPUT --verify-only`; seu JSON está salvo junto ao inventário. Para reproduzir em outra máquina, usar um checkout do fonte e a build da mesma série, com o banco de comandos e headers gerados disponíveis. `--warnings` restringe a análise de sintaxe a sete arquivos centrais; `--all-warnings` cobre os 86 C/C++ alterados encontrados nesta build.
