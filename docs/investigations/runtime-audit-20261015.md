# Execução de jogos — auditoria de 15/10/2026

O contêiner examinado usa Wine 10 ARM64EC, FEX 2610 e DXVK 3.1.1 ARM64EC. A consulta direta `wine --version` retornou `wine-10.0`, abaixo da recomendação de Wine 10.1 do DXVK atual; eventuais backports do distribuidor precisam ser verificados pelo comportamento. O VKD3D selecionado ainda é 2.8. Atualizar Box64 não atualiza automaticamente esse caminho ARM64EC. A nova build Quasar atua abaixo dessas camadas; os testes Vulkan nativos não certificam jogos Windows.

As identidades consultadas, fontes selecionadas e inventário sanitizado estão em [evidências públicas](../../data/devices/SM-S926B/2026-10-15-mesa-runtime/public/). Arquivos de configuração originais, DLLs, logs completos e backups permanecem locais. Nenhuma alteração no Faux foi necessária.

## Componentes encontrados

| Componente | Estado observado | Decisão nesta entrega |
| --- | --- | --- |
| Wine/Proton | Perfil `Wine-10-arm64ec-0`, descrito pelo distribuidor como Proton 10 ARM64EC; isso não identifica uma release oficial da Valve. | Preservar o conjunto Wine, ntdll, winevulkan e módulos Unix compatíveis. |
| FEX | Conteúdo 2610 e DLLs/módulos Unix instalados com hashes correspondentes. | Habilitar explicitamente `FEX_DISKCACHE=1`, com backup. Não desabilitar TSO para obter números melhores. |
| Box64 | Versão 0.4.1 configurada; não demonstra que traduza o executável x64 desse contêiner ARM64EC. | Registrar o atraso frente à release 0.4.4, sem tratar o binário Linux Box64 como substituto direto de um módulo EC. |
| DXVK | 3.1.1-1 GPLAsync ARM64EC; d3d11/dxgi instalados correspondem ao conteúdo escolhido. | Preservar a versão atual e validar o caminho de cópias core/KHR pelo Wrapper. |
| VKD3D | 2.8 selecionado. | Obter o WCP 3.0.1 ARM64EC, verificar o digest publicado e arquitetura das DLLs; manter como candidato separado até validar Wine/DX12. |
| Driver | O contêiner apontava para `Quasar Megallan`, não para o ZIP v0.3.7 entregue ao Download. | Instalar a nova build em diretório separado e selecionar no contêiner, com backup da configuração. Atalhos com override próprio precisam ser identificados em cada jogo. |

O registro de instalação distingue uma alteração realmente aplicada de uma proposta. O script recusa modificar a configuração enquanto o Winlator ou um jogo estiver ativo e confere novamente o arquivo antes da troca.

## Box64, FEX e arquiteturas

O launcher consultado executa Wine ARM64EC diretamente. `HODLL=libwow64fex.dll` escolhe o módulo WOW64 de 32 bits; esse nome isolado não comprova o tradutor x64. Em Wine x86-64 comum, o launcher usa o executável Box64. Os dois caminhos precisam de medições separadas.

DLLs ARM64EC podem usar o campo PE originalmente associado a x64 junto com metadados CHPE. A arquitetura foi conferida com LLVM; classificar tudo como x86-64 apenas pelo campo bruto `0x8664` seria incorreto. Jogos x64 ainda exigem tradução de CPU quando Wine/DXVK são nativos ARM64EC.

A release [Box64 0.4.4](https://github.com/ptitSeb/box64/releases/tag/v0.4.4) tem melhorias de tradução e cache. O caminho experimental `box64ec` na fonte consultada ainda não equivale ao Dynarec Box64 usado normalmente no Linux; não há validação de uma troca direta do FEX por ele neste aparelho.

O [FEX 2610](https://github.com/FEX-Emu/FEX/releases/tag/FEX-2610) já está instalado. A fonte consultada inclui correções de integração ARM64EC/WOW64, limite de 1 GiB para arquivos do cache e remoção de entradas antigas. Cache de tradução em disco pode reduzir trabalho repetido de CPU; não aumenta por si só a capacidade da GPU. O cache em RAM é outra opção e não foi ativado.

As configurações do FEX combinam defaults, arquivos globais/por aplicativo e ambiente. Não atribuir configurações históricas de outro pacote Winlator ao contêiner atual. Em particular, há capturas antigas de outro aplicativo Android; elas não provam que o TSO esteja desligado aqui. A precisão reduzida de x87 e o desligamento de TSO têm efeitos observáveis e exigem controles próprios.

## Proton ARM64 e x86/x86-64

O [Proton upstream consultado](https://github.com/ValveSoftware/Proton/blob/bc896217ffcd67f892f952b010f898fe7bd0f0a1/README.md#arm64-builds) oferece alvo ARM64 e exige host ARM64 para a build correspondente. Esse alvo não é um pacote para executar dentro de um Steam x86 traduzido pelo FEX. Os WCPs Android usam uma integração Bionic específica; o rótulo “Proton 11” não garante equivalência ao runtime oficial.

Uma atualização precisa manter os dois lados PE/Unix do Wine e a interface dos módulos FEX compatíveis. Trocar somente `winevulkan.so` por uma versão de outro Wine pode quebrar essa interface. As DLLs atuais não correspondem à ponte experimental Quasar antiga; portanto, a existência daquela ponte no repositório não significa que suas extensões privadas estejam funcionando neste contêiner.

## DX11 / DXVK

O [suporte atual do DXVK](https://github.com/doitsujin/dxvk/wiki/Driver-support) recomenda Vulkan 1.4 e Wine recente. A fonte consultada também permite certas combinações Vulkan 1.3 com as extensões necessárias. Alterar apenas a string de versão do Wrapper não implementa maintenance5/6, robustness2, depth clip ou demais capacidades exigidas.

O Quasar usa identificação compatível com Samsung quando carregado pelo Wrapper para preservar os decoders BC1–BC3 nativos nesse caminho. O DXVK tem políticas por driver para algumas otimizações; isso merece medição específica. Forçar identificação RADV globalmente pode selecionar outro caminho da camada BCn e não foi adotado como atalho de desempenho.

Passaram 18 casos de cópia de imagem no caminho loader Android do Winlator → Wrapper instalado → nova build, incluindo entradas core/KHR e BC1/BC3/BC4/BC5/BC6/BC7. Isso valida essa integração Vulkan, sem substituir um teste de jogo DX11, cache frio ou apresentação por Wine.

## DX12 / vkd3d-proton

A [release 3.0.1](https://github.com/HansKristian-Work/vkd3d-proton/releases/tag/v3.0.1) reúne mudanças relevantes em clears, descartes, render passes e queries, incluindo GPUs com renderização por tiles. A versão 2.8 do contêiner é um candidato real a atualização, mas um pacote x64 e um pacote ARM64EC não são intercambiáveis apenas por terem o mesmo número.

O candidato obtido do [WCP Hub](https://github.com/Arihany/WinlatorWCPHub/releases/tag/VKD3D-PROTON-ARM64EC) é `vkd3d-proton-arm64ec-3.0.1.wcp`, SHA-256 `b07ffea99eaddf50ff7aa4873a7e478c03aa9c66279571b090fbd8340b24b86e`, conferido com o digest publicado. O LLVM reconhece os componentes system32 como ARM64EC. O pacote foi preparado para ensaio, sem substituir silenciosamente as DLLs selecionadas.

Quatro filas de uma mesma família Vulkan não significam quatro engines independentes. As otimizações de transferência do VKD3D precisam considerar as famílias realmente expostas pelo driver. Também não se deve deduzir suporte real a shader model/feature level apenas das opções `6_6`/`12_1` do launcher.

## Limites da validação Windows

Foi criado o [probe D3D](../../quasar/tools/d3d-runtime-probe.c), compilado em x86 e x86-64: verificação de threads/atômicos e leitura de pixels após clear/copy em DX11 e DX12. O modo CPU passou no Windows host nas duas arquiteturas.

No laboratório Android isolado, o Wine falhou antes de executar o probe. A instrumentação observou `mprotect(..., PROT_READ|PROT_EXEC)` recusado com `EACCES` ao carregar ntdll, seguido de falha de inicialização. A execução via `run-as` não foi equivalente a um jogo iniciado pelo aplicativo. Isso impede afirmar aprovação ou reprovação de FEX, DXVK ou VKD3D a partir dessa tentativa. Não foram alteradas políticas do Android para contornar a falha.

Faltam ensaios completos de jogos DX11/DX12, dos defeitos de materiais/sombras do RE2 e do renderizador Vulkan nativo do RDR2, com runtime efetivamente carregado, cena, caches e temperatura registrados. Não há ganho de FPS em jogos certificado nesta auditoria.
