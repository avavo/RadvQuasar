# Quasar/Xclipse 940 — auditoria RADV 920 e primeira fronteira de integração

Data: 2026-09-19. Alvo físico: SM-S926B (`e2s`), firmware
`S926BXXSHDZH3`, SGPU `device=0x73a0`, `chip_rev=0x02600200`, família 147.

## Resultado executivo

- **PROVADO NO S926B:** a API nova `sgpu_pipeline_create_nir_shader()` recebe
  NIR pertencente ao chamador, copia somente o resultado semântico/XIR e chega
  ao caminho Quasar já comprovado. O cliente recompilado com NDK r29 executou
  `SSBO[0] + 1 -> SSBO[16]`, trocou o BO de dados/descritor/BO-list depois da
  fence e terminou com readbacks corretos, guards limpos, três fences e nenhum
  fault/reset. Resultado `nir_resource_rebind_gpu=PASS`, sem retry.
- **PROVADO NO S926B:** a função menor do overlay,
  `sgpu_nir_compile_program()`, produziu 65.536 bytes idênticos ao pipeline;
  esses mesmos bytes completaram três CS/WAIT no aparelho. Isso prova a ponte
  Quasar, não uma chamada RADV runtime.
- **PROVADO SOMENTE NO HOST:** o construtor com NIR emprestado pode ser chamado
  duas vezes sobre o mesmo `nir_shader`, preserva ownership do chamador e gera
  bytes idênticos ao pipeline anterior. O fork Jim/Mesa 26.2.1 foi configurado
  com NDK r29 e compilado por completo para Android/aarch64: 839/839 ações e
  `libvulkan_radeon.so` produzido com NIR, ACO, pipeline compute, descriptors,
  command buffers e winsys. Isso prova a linha de build, não compatibilidade
  com o 940 nem execução Vulkan.
- **PROVADO SOMENTE NO HOST:** o overlay opt-in ligou quatro fontes do
  compilador Quasar diretamente ao ICD RADV e concluiu 843/843 ações. O hook
  de pipeline compute clona o NIR RADV e chama a ponte fail-closed; permanece
  desligado por padrão, não foi executado e nunca instala seu programa.
- **INFERÊNCIA:** a separação do fork 920 entre CP/registers e shader/
  descriptors é o melhor desenho para a futura integração 940.
- **NÃO PROVADO:** não existe ainda chamada Vulkan real, objeto RADV real,
  `VkQueue`, command buffer RADV ou dispatch originado no loader. Este marco
  não autoriza chamar RADV ou Vulkan Compute de funcional.

O avanço desta etapa é uma fronteira real de compilador: RADV poderá entregar
seu NIR canônico ao Quasar sem reparsing de SPIR-V e sem transferir ownership.
Nenhum código do 920 foi copiado, e o backend SGPU já provado foi preservado.

## Baseline RADV Android reproduzido

O checkout Jim em `b14b8774b8b139a6f11f0948e499ab8cef663d14` compilou
839/839 passos com Mesa 26.2.1, Meson 1.5.2, Ninja 1.13.2, NDK r29/API 34 e
glslang 16.6.0. O artefato resultante foi inspecionado, mas deliberadamente
não enviado nem carregado no aparelho:

```text
artifact=src/amd/vulkan/libvulkan_radeon.so
format=ELF64 little-endian DYN AArch64
soname=libvulkan_radeon.so
export=vk_icdGetInstanceProcAddr
size=110452088
sha256=7BD407464F571D6BA272C568A9B4C4A5AEF03CB6722FFD8D9FFC9A9E66EE0F23
gpu_tested=0
safe_for_xclipse940=0
```

O script `quasar/scripts/build-jim-radv-reference.ps1` fixa o commit auditado,
recusa diretório de saída existente, gera o cross-file NDK e grava manifesto.
Ele termina com um aviso BUILD-ONLY: o driver continua contendo configuração
920/530 que não pode ser promovida ao 940 só porque o PCI ID coincide.

Com `quasar/radv-integration/0001-quasar-nir-shadow.patch` e
`-QuasarSourceDirectory`, um segundo build limpo produziu:

```text
actions=843/843
artifact_bytes=110514656
artifact_sha256=9F1A00DDCA68979977038DF4CB0E34E8A9E5FA9C7D42A2D5E1268D001D8F1204
linked_symbol=sgpu_nir_compile_program
runtime_switch=RADV_QUASAR_SHADOW (default off)
program_installed=0
gpu_tested=0
```

Isso prova que Mesa 26 RADV e o compilador Quasar compilam/ligam no mesmo ICD
e fixa o hook exato de NIR canônico. Não prova que um NIR RADV real chegou ao
hook em runtime.

## Correção das premissas recebidas

A auditoria do checkout não encontrou `quasar/src/sgpu_isa.c`,
`quasar/include/sgpu_isa.h` nem `isa/xclipse-isa.xml`. Também não encontrou os
artefatos citados como `address_gpu=PASS`, 23/23, `B[id] = id`, múltiplas lanes,
endereço por VGPR ou `B[id] = A[id] + 1` com dois bindings. O estado verificável
continua sendo um SSBO set 0/binding 0 de 64 KiB, incluindo rebind para outra
VA; binding 1 continua como caso de rejeição nos fixtures atuais.

Essas afirmações foram classificadas como **NÃO PROVADO** e não foram usadas
como capabilities. UAPI, BO/VA, BO-list, IB/CS, fence/readback, relocations,
pipeline persistente e rebind de programa/dados permanecem
**PROVADO NO S926B** pelos relatórios versionados.

## Auditoria do JimVulkan/radv-xclipse

Fonte auditada: `b14b8774b8b139a6f11f0948e499ab8cef663d14`, tag `v1.0.0`,
mudança principal `2c1bcb4ea3ffb16157d2fb55139c5c9e1edfa32e`, Mesa 26.2.1.
A comparação normalizada contra o tarball oficial Mesa 26.2.1 encontrou 88
arquivos adicionados/modificados sob `src/amd` e `src/vulkan`.

### KMD/winsys e Android

| Componente 920 | Classe | Uso no 940 |
| --- | --- | --- |
| abertura DRM/SGPU e detecção de bus Android | ADAPTAR | Interfacear com o backend Quasar; o detector 920 não conhece chip rev 940. |
| GEM, mmap, BO, VA e BO-list | REFERÊNCIA | Quasar já tem caminho menor comprovado; usar interfaces RADV, não substituir a implementação. |
| PRIME/import/export | REFERÊNCIA | Não necessário ao primeiro compute e não revalidado neste marco. |
| contexto, IB e submit | ADAPTAR | Conectar `radv_winsys` ao lifecycle Quasar já comprovado. |
| fences/timeline syncobj | ADAPTAR | Somente após mapear completion real; manter CS seqno/WAIT_CS como oráculo atual. |
| cache BO/IB e residência | REFERÊNCIA | Útil depois do primeiro dispatch RADV; complexidade prematura agora. |
| user fence desabilitada para `0x73a0` | NÃO PORTAR | ID PCI compartilhado não prova comportamento 940. |
| fallback GTT, heaps PAL e MTYPE knobs | NÃO PORTAR | Políticas 920 sem evidência no S926B. |
| build Android NDK r29/stubs/libdrm estático | PORTAR DIRETO | Estrutura de build e empacotamento, sem parâmetros de hardware. |

### RADV

| Componente 920 | Classe | Uso no 940 |
| --- | --- | --- |
| instance/physical device/device | ADAPTAR | Criar perfil explícito 940, sem fallback Vangogh nem capability inventada. |
| queue e command pools | ADAPTAR | Preservar objetos RADV; submit final deve chamar a interface Quasar. |
| command buffers/dispatch | ADAPTAR | Primeiro milestone: compute mínimo e restrito. |
| pipeline compute e `radv_shader_spirv_to_nir` | ADAPTAR | Entregar NIR já pertencente ao RADV pela nova API emprestada. |
| descriptors/resources/memory | ADAPTAR | Começar com o contrato único comprovado; criar tabela geral somente com nova evidência. |
| ACO e seleção NIR | REFERÊNCIA | Localização dos hooks e hazards; não assumir ISA AMD/Xclipse equivalente. |
| physical-device capability/format hacks | NÃO PORTAR | Vários valores são 920 e gráficos; não necessários ao primeiro compute. |
| meta BC decode, imagens, DGC, queries, graphics pipeline | NÃO PORTAR | Fora do primeiro caminho compute e sem prova 940. |
| WSI e mudanças de `vk_graphics_state` | NÃO PORTAR | Graphics/WSI fora do escopo. |

### Backend Xclipse

| Componente 920 | Classe | Uso no 940 |
| --- | --- | --- |
| split `gfx_level`/`gfx11_shader_core`/`desc_gfx_level` | REFERÊNCIA | Modelar CP, ISA, descritor e mapa de registers separadamente. |
| packed local invocation IDs | REFERÊNCIA | Gerar testes 2D/3D antes de portar. |
| ACO waitcnt/NOP/hard-clause/scheduler changes | REFERÊNCIA | Checklist para novos kernels, não implementação 940. |
| `ac_titan_kmap.h`, `ac_titan_regmap.h` | NÃO PORTAR | Mapa M1/Xclipse 530; S926B usa plataforma M2. |
| `radv_xclipse_ctxinit.h` | NÃO PORTAR | Captura PAL A55/530, não contexto 940. |
| regra ampla `pci_id == 0x73a0` | NÃO PORTAR | Colapsa 920/530/940 e mascara divergências. |
| shader/descriptor/format encodings do 920 | REFERÊNCIA | Só promover após comparação e execução no S926B. |

### Sincronização

- **GPU-real:** CS seqno + WAIT_CS + efeito de memória/guards no S926B.
- **CPU-assisted:** espera CPU por sync file importado; pode ser ponte de
  compatibilidade, mas não prova progressão puramente GPU.
- **hack/test-only:** pular waits, omitir BO_HANDLES, forçar `expired=1` ou
  sinalizar syncobj em CPU, como no fork mxxme. Classificação **NÃO PORTAR**.

## Matriz 920 ↔ 940

| Tema | 920 | 940 | Status | Evidência | Ação |
| --- | --- | --- | --- | --- | --- |
| modelo | chip rev `0x00600201` | `0x02600200` | divergente | fonte Jim + INFO S926B | perfil 940 explícito |
| ID | `0x73a0` | `0x73a0` | igual mas insuficiente | fonte + INFO | nunca detectar só por PCI ID |
| register map | CP GFX10.3, perfis M0/M1 | kernel s5e9945/M2 | divergente | fontes estáticas | não portar Titan/A55 |
| shader core | marcado GFX11 no fork | encoder Quasar restrito funciona | compatibilidade parcial, **INFERÊNCIA** | fork + GPU Quasar | testes byte/GPU por forma |
| descriptors | perfil GFX11/920 | descritor raw 16 B restrito comprovado | parcial | capturas/execução S926B | manter contrato fail-closed |
| sync | syncobj + workarounds | seqno/WAIT_CS comprovado | divergente | código + logs | adaptar sem CPU-signal falso |
| resources | RADV geral | set0/binding0/64 KiB | divergente | código/testes atuais | primeiro RADV usa subconjunto atual |
| graphics/WSI | presente com hacks 920 | 0% | não compatível | ausência de prova | adiar |

## Relatório obrigatório — 22 itens

1. **Arquivos/componentes 920 reutilizados:** nenhum arquivo copiado.
   Estrutura de build NDK r29 é **PORTAR DIRETO** e o RADV Android completo
   compilou 839/839; resultado **PROVADO SOMENTE NO HOST**.
2. **Componentes adaptados:** ownership NIR ao estilo `radv_pipeline_compute`,
   versão Mesa 24/26, e fronteira pipeline Quasar; **PROVADO NO S926B** para a
   fronteira e **NÃO PROVADO** dentro de RADV.
3. **Somente referência:** split CP/shader/descriptor, hooks ACO/NIR, winsys,
   packed IDs, caches e logging; **INFERÊNCIA** para 940.
4. **Descartados:** Titan/A55, detector só por 0x73a0, heaps/MTYPE/formatos 920,
   sync artificial, graphics/WSI; **PROVADO SOMENTE NO HOST** pela leitura do
   código, com inadequação 940 classificada por evidência do S926B.
5. **Diferenças 920/940:** chip rev, mapa de plataforma, modelo conhecido,
   políticas de sync/memória e escopo de recurso; tabela acima.
6. **Evidências:** fontes Jim/Mesa, kernel s5e9945, INFO do S926B, logs CS/
   WAIT/readback e testes fail-closed; rótulos nas seções acima.
7. **Código novo Quasar:** `sgpu_pipeline_create_nir_shader`, validação de
   ownership, `sgpu_nir_compile_program`, cliente RADV-shaped, overlay shadow,
   compatibilidade Mesa 26 e scripts portáveis; APIs Quasar
   **PROVADO NO S926B**, overlay RADV **PROVADO SOMENTE NO HOST**.
8. **Infraestrutura RADV integrada:** o ICD RADV Android agora liga o
   compilador Quasar e possui chamada shadow opt-in em `radv_compile_cs`;
   843/843 **PROVADO SOMENTE NO HOST**. A chamada não foi executada e seu
   programa não é instalado; integração runtime permanece **NÃO PROVADO**.
9. **Winsys:** backend Quasar próprio preservado e GPU-validado; adaptador
   `radv_winsys` ainda ausente. Quasar **PROVADO NO S926B**, RADV **NÃO PROVADO**.
10. **BO/memory/VA:** criação, mmap, VA, BO-list, rebind e teardown Quasar
    **PROVADO NO S926B**; caminho RADV **NÃO PROVADO**.
11. **Synchronization:** seqno/WAIT_CS/fence real **PROVADO NO S926B**; timeline
    semaphores/fences Vulkan **NÃO PROVADO**.
12. **Queue/command buffer:** submit Quasar **PROVADO NO S926B**; VkQueue e
    command buffer RADV **NÃO PROVADO**.
13. **Resources/descriptors:** um SSBO set0/binding0 de 64 KiB e rebind de BO/
    descriptor **PROVADO NO S926B**; dois bindings/tabela geral **NÃO PROVADO**.
14. **NIR/XIR:** Mesa 24 NIR → lowering → XIR → emitter **PROVADO NO S926B**;
    NIR emprestado e bridge direto **PROVADO NO S926B**; NIR originado no RADV
    em runtime **NÃO PROVADO**.
15. **Compiler:** compilador restrito para formas golden existentes
    **PROVADO NO S926B**; compilador genérico/ACO 940 **NÃO PROVADO**.
16. **Testes host:** `nir_constructor_test=PASS`, sucesso repetido 16, rejeição
    repetida 16, bytes legacy iguais, duas chamadas sobre o mesmo NIR e três
    recursos inválidos; **PROVADO SOMENTE NO HOST**.
17. **Testes S926B:** binário novo SHA-256
    `7370D1DE78750771EDE8A39A6B8A358E8D6D5CC1C08609447F5C5CAB9163F773`;
    três CS/WAIT, seqnos 1/2/3, readbacks `13579be0` e `2468ace1`, controle sem
    mudança, equivalência bridge/pipeline e `fault_count=0`;
    **PROVADO NO S926B**.
18. **Vulkan/RADV real:** o ICD real foi compilado e inspecionado no host, mas
    não houve loader, `vkCreateInstance`, device ou dispatch. Runtime
    **NÃO PROVADO**.
19. **Regressões:** construtor host e rebind de recurso completo no aparelho;
    **PROVADO NO S926B**. A suíte histórica completa não foi reexecutada nesta
    etapa e continua afetada por normalização CRLF; **NÃO PROVADO** nesta rodada.
20. **Integração RADV:** **12%**. Há baseline RADV Android reproduzível,
    hook shadow ligado e fronteira NIR, mas zero objetos RADV executando;
    estimativa, **INFERÊNCIA**, não métrica de teste.
21. **Vulkan Compute:** **0% end-to-end por Vulkan/RADV**. O substrato compute
    restrito Quasar está aproximadamente 50%, mas não deve ser contado como
    Vulkan; ambos são estimativas **INFERÊNCIA**.
22. **Próximo blocker concreto:** promover o hook já buildável para armazenar
    o programa Quasar num objeto RADV restrito e implementar a ponte mínima de
    BO/VA/submit/sync no `radv_winsys`, mantendo perfil 940 explícito e fechado.
    Depois, um app Vulkan mínimo deve produzir o readback +1 no S926B; até lá
    o ICD não será carregado no aparelho.

## Testes e hashes desta etapa

Host, Mesa 24.3.4:

```text
nir_constructor_test=PASS repeated_success=16 repeated_lower_reject=16
legacy_bytes_equal=1 borrowed_mesa_nir=2 direct_program_bridge=2 ownership_preserved=1
source_overwritten=1 short_export_unchanged=1 resource_reject=3 gpu_tested=0
```

Executável host SHA-256, cache Mesa reconstruído `build-windows-r29-05`:
`3D2B3F2ED02B5C2A39C8F265225ADA511CB1570FB8B090AD2E7A93BB16A9DB39`.

S926B, execução 2026-09-19 18:37:37 UTC:

```text
radv_nir_seam rc=0 nir_owned_and_destroyed_by_caller=1 gpu_opened=0
nir_resource_rebind_before_fence rc=-1 pass=1 same_resources=1
nir_resource_rebind_before  rc=0 pass=1 readback=13579be0 seqno=1
nir_resource_rebind_upload  rc=0 pass=1 data_handle=5 old_data_handle=2
nir_resource_rebind_after   rc=0 pass=1 readback=2468ace1 seqno=2
nir_resource_rebind_control rc=0 pass=1 readback=2468ace1 seqno=3
nir_resource_rebind_gpu=PASS
```

`run.log` SHA-256:
`8D063855DCA198E1A20B91B8EFAFA1CA3DDA36E1DAF8864E9F218EB99D5E95F9`.
`dmesg` permaneceu negado; logcat e consultas SGPU não mostraram fault/reset.

Ponte direta no S926B, execução 2026-09-19 19:10 UTC:

```text
radv_nir_bridge rc=0 bytes=65536 gpu_opened=0 nir_owned_by_caller=1
radv_nir_program_bridge rc=0 bytes_equal_pipeline=1 bytes=65536 gpu_opened=0
nir_resource_rebind_gpu=PASS
```

Binário SHA-256:
`7370D1DE78750771EDE8A39A6B8A358E8D6D5CC1C08609447F5C5CAB9163F773`.
`run.log` SHA-256:
`4E6F89CFDFADE5791BD96F489AB09AEE6A68BEBF7F983A6718A026F1A21338F6`.

## Arquivos alterados diretamente por esta integração

- `quasar/include/sgpu_pipeline.h`
- `quasar/src/sgpu_pipeline_nir.c`
- `quasar/src/sgpu_nir_frontend.c`
- `quasar/src/sgpu_nir_lower.c`
- `quasar/src/sgpu_nir_bridge.c`
- `quasar/tools/sgpu-nir-resource-rebind-client.c`
- `quasar/tests/test_pipeline_nir.c`
- `quasar/scripts/build-nir-client.ps1`
- `quasar/scripts/build-mesa-nir.ps1`
- `quasar/scripts/build-jim-radv-reference.ps1`
- `quasar/radv-integration/0001-quasar-nir-shadow.patch`
- `quasar/radv-integration/README.md`
- `quasar/scripts/zig-meson-wrapper.py`

Os demais arquivos modificados no worktree pertencem aos marcos de sessão,
rebind de programa e rebind de recurso imediatamente anteriores e foram
preservados.
