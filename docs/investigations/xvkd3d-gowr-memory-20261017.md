# XVKD3D, Quasar 0.4.5 e memória — 17/10/2026

## Contexto confirmado pelo usuário

O relato compara o Jim, que apresenta mais recompilação/congelamentos, ao
Quasar 0.4.5, que apresenta melhor comportamento nesse trecho. A porcentagem
mostrada pelo jogo não mede diretamente acertos do cache Vulkan. O crash com
`vkDestroySurfaceKHR` aconteceu no Quasar 0.4.5 usando **outra VKD3D**, não o
WCP analisado aqui. Sua causa continua aberta. A correção de frontface em
outros jogos não foi validada como correção da água no Zelda.

## WCP recebido: problema confirmado no binário

Arquivo `XVKD3D-0.4-3.0.1.wcp`, SHA-256
`ddd9e758be51575bb68c77845fd533e869e424cbedfa59206e7f39c4881ab4cc`.
Extraído e inspecionado sem executar DLLs ou instalar o pacote. Há duas DLLs
x64 e duas x86. Os resultados e hashes individuais estão em
[inspeção](../../reports/xvkd3d-20261017/wcp-inspection.json).

A tabela de opções de **ambas** as `d3d12core.dll` contém:

| Opção | Máscara | Bit |
| --- | --- | ---: |
| esx_no_rt_libraries | 0x8000000000000000 | 63 |
| esx_swapchain_device_wait | 0x0800000000000000 | 59 |
| damage_not_zeroed_allocations | 0x0800000000000000 | 59 |

A inspeção localizou as strings no PE, converteu seus offsets em endereços
virtuais e encontrou as entradas da tabela de configuração apontando para
elas. A igualdade das máscaras é confirmada nas arquiteturas 0x8664 e 0x014c.
Não é uma conclusão extraída apenas do README ou de strings soltas.

Ativar a opção de swapchain pela configuração também ativa a opção de teste
de alocações. No upstream v3.0.1, `heap.c` deixa de forçar alguns clears e
`memory.c` pode preencher alocações com 0xff nessa configuração. Isso muda
comportamento e custo do alocador; não prova relação com o crash relatado,
que ocorreu usando outra VKD3D. O nome de configuração combinado da versão
0.5, `esx_xclipse_workarounds`, não consta nesse binário 0.4.

Fontes correspondentes: [workflow antigo](https://github.com/souza60029-wq/XVKD3D/blob/e422ecb/.github/workflows/build.yml),
[flags upstream](https://github.com/HansKristian-Work/vkd3d-proton/blob/3b10bd7a7ec6a7347e616cf8bea59333afec2255/include/vkd3d.h),
[alocador upstream](https://github.com/HansKristian-Work/vkd3d-proton/blob/3b10bd7a7ec6a7347e616cf8bea59333afec2255/libs/vkd3d/memory.c).

## Patch atual e o que pode ser aproveitado

Referência XVKD3D: `92ebe5f46a982d04d581b78943fd3b186c115ec2`.
Referência VKD3D-Proton v3.0.1: `3b10bd7a7ec6a7347e616cf8bea59333afec2255`.
O patch atual do repositório é rejeitado na linha 9 por falta de prefixos de
diff. Corrigir somente os prefixos ainda revela contexto com indentação
diferente em raytracing_pipeline.c. Foi preparado um patch normalizado,
sem alteração adicional da lógica proposta pelo autor. Ele passa aplicação
normal e reversão no upstream fixado. **Não foi compilado nem instalado.**

[Patch normalizado](../../reports/xvkd3d-20261017/esx-xclipse-v4-format-fixed.patch) e
[validação](../../reports/xvkd3d-20261017/patch-validation.json).

A ideia aproveitável para investigação de memória é a espera de todas as filas
antes da destruição de swapchain, na camada VKD3D. Ela não é um conversor BCn
nem uma mudança de política de cache do driver. No código analisado:

- A espera extra só está no ramo sem swapchain maintenance1.
- O teste automático exige vendorID Samsung 0x144d. O Quasar informa AMD
  0x1002; trocar driverID para Samsung não muda vendorID. Portanto, não basta
  importar o WCP para demonstrar que o ajuste foi ativado com Quasar.
- O patch chama DeviceWaitIdle antes de adquirir o lock da fila de apresentação.
  A especificação exige sincronizar acesso host a todas as filas pertinentes.
  Os locks de todas elas e o retorno da espera precisam ser auditados antes
  de tratar esse caminho como seguro no jogo.
- Na versão 0.5, os dois ajustes compartilham o bit 63. Isso elimina a colisão
  com o bit 59, mas forçar a flag também altera bibliotecas de ray tracing.
  Para medir somente memória de apresentação, os controles devem ser separados.

Não há medição de 200 MB neste repositório que permita reproduzir essa economia
como número geral. Pode haver liberação de recursos antigos ao trocar a
swapchain; a grandeza depende das imagens, filas, recriações e implementação.
Idle garante conclusão, não uma quantidade fixa de RAM devolvida ao sistema.

Fontes: [patch analisado](https://github.com/souza60029-wq/XVKD3D/blob/92ebe5f46a982d04d581b78943fd3b186c115ec2/patches/esx-xclipse-v4.patch),
[swapchain upstream](https://github.com/HansKristian-Work/vkd3d-proton/blob/3b10bd7a7ec6a7347e616cf8bea59333afec2255/libs/vkd3d/swapchain.c),
[contrato DeviceWaitIdle](https://docs.vulkan.org/refpages/latest/refpages/source/vkDeviceWaitIdle.html).

## O que a assertion de Wine informa

No Wine 10.0, `loader_thunks.c` recebe um NTSTATUS de UNIX_CALL e testa zero;
a chamada Vulkan `vkDestroySurfaceKHR` em si retorna void. No lado Unix, o
thunk chama a função de destruição e retorna STATUS_SUCCESS normalmente.
Portanto, a assertion aponta falha da ponte/chamada durante a destruição;
não identifica por si só falta de memória nem recompilação de shaders.
A versão exata de Wine do relato ainda não foi identificada. O número de
linha varia; o arquivo 10.0 é uma referência de implementação, não prova
que o dispositivo usava esse build.

A próxima coleta útil é o NTSTATUS e a pilha anteriores à assertion, mais
os handles e a ordem de criação/destruição de superfície e swapchain na
mesma VKD3D/Wine usados no crash. Não se deve silenciar a assertion nem
inserir esperas globais no driver como se já houvesse causa comprovada.

[Wine loader](https://github.com/wine-mirror/wine/blob/wine-10.0/dlls/winevulkan/loader_thunks.c),
[Wine Unix thunk](https://github.com/wine-mirror/wine/blob/wine-10.0/dlls/winevulkan/vulkan_thunks.c).

## BCn: mesmo bitrate não significa equivalência nem RAM total igual

Os formatos comprimidos propostos têm o mesmo tamanho de payload em cada par,
mas codificam valores de maneiras diferentes. Decodificar BC7 e recodificar
em ASTC não reconstrói informação que já foi perdida na compressão original;
a etapa pode acrescentar erro. O custo de transcodificação continua existindo
no upload, embora a amostragem do carrier seja nativa depois.

O Quasar já tem carriers BC3/EAC opcionais, com falhas de qualidade documentadas
em [resultados anteriores](independent-bcn-regression-20261016.md).
BC4 UNORM atualmente escolhe BC3 alpha no modo comprimido, não EAC R11.
As flags internas dos carriers ASTC BC5/BC7 estão desativadas no perfil atual.
Não foram ativadas nesta análise.

O layout emulado atual conserva o plano BCn original e um plano amostrado.
Enquanto esse desenho for mantido, o payload estimado é:

| Textura 4096×4096, sem mips | BCn original | Original + decode atual | Original + proposta |
| --- | ---: | ---: | ---: |
| BC4 → EAC R11 | 8 MiB | 24 MiB | 16 MiB |
| BC5 → EAC RG11 | 16 MiB | 48 MiB | 32 MiB |
| BC7 → ASTC 4×4 | 16 MiB | 80 MiB | 32 MiB |
| BC6H → RGB9E5 | 16 MiB | 144 MiB | 80 MiB |

São contas de payload, não medições do jogo. Excluem alinhamento, metadados,
temporários, mips e layers. [Modelo](../../reports/xvkd3d-20261017/payload-model.json).
RGB9E5 tem expoente compartilhado e não representa valores negativos: não
substitui BC6H signed de modo geral. RGBA8 UNORM também não preserva a faixa
HDR de modo transparente.

Um caminho a avaliar futuramente é dispensar o plano BCn original para imagens
somente de amostragem, com restrições explícitas de usage, aliases, sparse e
cópias/readbacks. Isso exige mudança do layout e testes próprios; não é obtido
simplesmente trocando o formato da tabela. Conversão com perda deve continuar
opcional e passar avaliação de máscaras, normais, iluminação e cópias.

[Formatos Vulkan](https://docs.vulkan.org/spec/latest/chapters/formats.html).

## HDR

`VK_EXT_hdr_metadata` permite associar metadados à swapchain. Não certifica
HDR10 no caminho completo e não restaura precisão ou highlights já perdidos
nas texturas. HDR de saída exige ainda formato, espaço de cor, composição e
apresentação compatíveis. Isso é separado da compressão ASTC HDR.

[HDR metadata](https://docs.vulkan.org/refpages/latest/refpages/source/VK_EXT_hdr_metadata.html),
[ASTC HDR](https://docs.vulkan.org/refpages/latest/refpages/source/VK_EXT_texture_compression_astc_hdr.html).

Nenhuma DLL do WCP nem biblioteca do Quasar foi substituída. O 0.4.5 entregue
permanece byte a byte igual. Esta revisão entrega evidência e um patch de
fonte aplicável; não certifica correção do crash, do Zelda ou economia medida.
