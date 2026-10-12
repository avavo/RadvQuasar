# RE2 DX12 — heap corrigido; abertura confirmada com ajustes de FEX

2026-10-09, SM-S926B/Xclipse 940, Winlator vanilla, Wine 10 arm64ec,
FEX 2609, vkd3d-proton 2.8 (`ac8760c00534b0c`). O usuário confirmou
“ta funcionando” na tentativa 07. Foi preservada a configuração ativa,
sem encerrar a partida. Aberturas repetidas ainda não foram validadas.
ASTC e a correção visual BCn ficam para depois da abertura.

## Configuração que abriu

- Driver **Quasar 940 v0.2.5 extensions250-r2** (patch 0046).
- `disablePresentWait=1` na configuração do Wrapper.
- `FEX_TSOENABLED=1`, `FEX_VECTORTSOENABLED=1`,
  `FEX_MEMCPYSETTSOENABLED=1` no ambiente do contêiner.
- Camada `libbcn_layer.so` **original**, restaurada antes de testar r2.
- Perfil FEX PERFORMANCE preservado; as três variáveis acima sobrescrevem
  suas opções TSO. O ambiente real confirmou os valores 1.

[Configuração persistida](raw/attempt07/container-working.json),
[ambiente real](raw/attempt07/environment-whitelist.txt),
[menu capturado](raw/attempt07/screen.png),
[log da execução confirmada](raw/attempt07/vkd3d-user-confirmed-working.log).
O FPS mudou entre capturas; depois o usuário confirmou o funcionamento.

O driver sozinho não corrigiu o congelamento observado. A abertura
confirmada usa o conjunto acima. Desligar present_wait sozinho não
resolveu; acrescentar TSO permitiu chegar ao menu. Não foi realizado
um teste com TSO ligado e present_wait ativo, pois o usuário passou
à partida. Não atribuir a TSO isoladamente a solução completa.

## Erro comprovado e correção de driver 0046

A tela inicial mostrou `renderdevicedx12.cpp:262`, Fatal D3D error (2).
O [log da tentativa 02](raw/attempt02/vkd3d.log) identificou a chamada:

```text
d3d12_resource_create_placed: Heap too small for the texture
(heap=16777216, res=17498112).
```

`res` inclui o deslocamento do recurso no heap. A camada BCn antiga
intercepta a criação da imagem, expandindo BC4–BC7, mas não intercepta
as consultas antecipadas de requisitos de memória de maintenance4.
O vkd3d dimensionava o heap com uma consulta menor que a criação real.
O [probe](../../../../quasar/tools/vk-image-requirements-probe.c)
reproduziu a divergência no aparelho.

O [patch de driver 0046](../../../../quasar/radv-integration/mesa-26.3-devel/wrapper-bcn-memory-20261009/0046-xclipse940-wrapper-bcn-memory-query.patch)
adapta essa consulta aos formatos expandidos da camada antiga sob
Wrapper Samsung/Xclipse 940. Ele não implementa decodificação BCn.
O pacote [extensions250-r2](../../../../packages/quasar940-adrenotools/extensions250-r2/README.md)
contém apenas ICD e metadados; nenhuma biblioteca do Winlator.

- Camada original + driver r2: **408/408 consultas compatíveis**,
  [resultado](raw/requirements-original-driver0046.log).
- Emulações externas desligadas + driver r2: **408/408 consultas compatíveis**,
  [controle nativo](raw/requirements-driver0046-native.log).
- O primeiro controle `no-layer` era inválido: desligava compute, mas
  deixava a emulação CPU do Wrapper ativa. O resultado foi preservado
  e não representa um teste nativo.
- O erro de heap não apareceu nas aberturas com r2 e camada original.
  Isso não comprova correção visual ou estabilidade geral.

O teste intermediário da camada externa 0004 também corrigiu as consultas
(408/408) e passou 39 comparações de upload/renderização com o baseline.
Ele não corrigiu o congelamento. A camada foi restaurada ao arquivo
original antes de testar r2, conforme o requisito de distribuição.

## Tentativas e localização da parada

| Tentativa | Configuração | Resultado observado |
| --- | --- | --- |
| 03–04 | r1 / externa 0004 | Erro de heap ausente; congelamento na abertura |
| 05 | r2 / original | Congelou em Checking downloadable content; processo vivo |
| 06 | r2 / original / present_wait desligado | Health Warning renderizado, depois congelou; processo vivo |
| 07 | r2 / original / present_wait desligado / TSO ligado | Menu alcançado e funcionamento confirmado pelo usuário |

O usuário confirmou que fechou e abriu o Winlator por conta própria
entre coletas. A troca de PID nessa ocasião não é evidência de crash.
Os seis contadores SGPU ficaram em zero; isso não exclui erros de
sincronização ou de API sem falha reportada pelo kernel.

Desligar KHR_present_wait alterou o caminho de latência do vkd3d e
o número de imagens de swapchain (3 → 4), mas não resolveu sozinho.
Os [logs](raw/attempt06/vkd3d-later.log) e a
[captura posterior](raw/attempt06/screen-later.png) permaneceram iguais.

Na tentativa 06, amostras diretas com PTRACE_SEIZE/INTERRUPT identificaram
a thread Linux 10011, thread Wine 014c, executando código JIT do FEX
no bloco convidado `0x141f5bea0`, dentro do executável do jogo.
Ela consumia CPU num laço de tarefas. Essa é a mesma thread que criou
o swapchain no log. As threads nativas do WSI esperavam em futex.
Esses estados localizam a parada, mas não provam a causa do bloqueio.
[Contextos coletados](raw/attempt06/all-thread-contexts.txt).

A captura com LLDB não terminou; o depurador foi encerrado e desanexado.
A evidência válida é a amostragem direta, não um backtrace completo
com símbolos. [Documentação do FEX usada para interpretar o JIT](https://wiki.fex-emu.com/index.php/Development:Debugging_Crash).

## Integridade e limites

- ICD r2: SHA256 `4333aab7aa648c0e47040dca9b37eb3f036d41e7b344e3abe6f7ac683d060128`.
- ZIP r2: SHA256 `f9987feb63bb14035a673a1f830f62fed42ae52dd20853694bbebe68616a655b`.
- libbcn_layer.so original restaurada:
  SHA256 `6ab820187c44b766224529b96f42198dd8db8c14a6fbe36cc11db9f953ef3d9e`.
- [Configuração original antes dos diagnósticos](raw/attempt01/container-before-logging.json).
- [Configuração antes do teste present_wait](raw/container-before-presentwait-test.json).

A correção de heap está no driver distribuível. Os ajustes de TSO e
present_wait pertencem à configuração de execução; outras pessoas precisam
reproduzi-los. Não houve substituição permanente de bibliotecas do launcher.
Uma execução confirmou a abertura; a afirmação “abrir sempre” ainda requer
repetições. As texturas BCn e a imagem pequena permanecem fora desta validação.
