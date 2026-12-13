# Integração experimental do PR #10

O [PR #10](https://github.com/avavo/Quasar/pull/10) adiciona uma cópia parcial da árvore do Jim e o BCnShim v1.0.12 como binário. A árvore do PR compartilha 1.750 de 1.756 arquivos comparáveis com o commit `1fb017bd`; as alterações específicas do PR são a restrição à 940, identidade e aliases de configuração. O Quasar atual mantém seu próprio Mesa, as correções posteriores e o significado existente das opções `QUASAR_*`.

O componente de Kirimu é distribuído como binário no PR; sua proveniência e hash estão em `PROVENIENCIA.md`. Não há fonte do shim no PR. `quasar/scripts/package-bcnshim.py` monta um ZIP AdrenoTools novo a partir de um ZIP do Quasar, colocando o shim antes do driver e o trailer `BCNREAL` no fim, como no PR. O SHA-256 do shim, a arquitetura, o trailer e o ZIP gerado são verificados. O pacote original permanece disponível sem o shim.

Em 12/12/2026, no Galaxy S24+ / Xclipse 940, a combinação com a biblioteca stripped da 0.4.9i abriu pelo HAL `HMI`. RGB96 e BC1 `tight` passaram. O BC7 `tight` não passou na tolerância de 1/255 da referência de CPU: 15.462/16.384 pixels diferentes, erro máximo 171/255. No mesmo teste, a 0.4.9i sem shim e com seu modo comprimido padrão também falhou (14.971 pixels, máximo 215/255); com `QUASAR_BCN_COMPRESSED=0` sem shim, passou exatamente. Esses resultados são específicos desse padrão e não provam desempenho ou qualidade em jogos.

O PR também remapeia nomes `QUASAR_BC7_ASTC_8X8` e `QUASAR_BC7_ASTC_ONLY` para outro carrier. Aqui eles continuam com a semântica que já tinham, para não alterar o perfil de memória existente. O binário BCnShim é opcional e não foi validado com RDR2; ele não é uma correção comprovada do travamento S2MPU.

## Seleção na 0.4.9j

O pacote 0.4.9j adiciona `quasar/bcn-selector/selector.c` antes dos dois binários. Sem variáveis, abre o BCnShim; `QUASAR_BCN=1` abre o driver anterior; `QUASAR_RAM=1` também abre o driver anterior e mantém seu perfil de memória comprimido. As variáveis precisam existir antes de abrir o Vulkan. `QUASAR_BCN_COMPRESSED=0` continua disponível no driver anterior para o caminho sem compressão.

No perfil `QUASAR_RAM=1`, BC3 é o carrier padrão para BC7, em vez do ASTC 12×12 que pode alterar visivelmente as cores. `QUASAR_BC7_ASTC_ONLY=1` continua disponível para ativar explicitamente o carrier compacto.

O seletor extrai o shim e o driver para um arquivo temporário privado no cache do aplicativo, carrega o HAL e remove o nome temporário após a abertura. O caminho do driver anterior usa um arquivo anônimo. A compatibilidade da extração com o processo e as restrições de cada aplicativo ainda requer teste real no Winlator. Se falhar ao abrir, consulte `QuasarSelector` no log do Android. O arquivo foi testado no aparelho por uma ferramenta de linha de comando com root; isso não equivale a teste dentro do aplicativo.

Por solicitação do usuário, o ZIP final contém somente `meta.json` e `vulkan.quasar.so`; a documentação e as atribuições ficam no repositório.

O teste no aparelho passou para BC1 no padrão e com `QUASAR_RAM=1`, e para BC7 com `QUASAR_BCN=1 QUASAR_BCN_COMPRESSED=0`. O BC7 padrão com o shim apresentou as diferenças informadas acima. O teste RGB96 também retornou falha na tentativa com o seletor; precisa ser investigado. RDR2 e o reinício do aparelho permanecem sem solução comprovada.

## Seleção e perfis na 0.4.9M

O padrão do pacote continua sendo o BCnShim. `QUASAR_BCN=1` e `QUASAR_RAM=1` continuam selecionando o RADV do Quasar. `QUASAR_BCN_FIDELITY=1`, `QUASAR_BCN_LOW_MEMORY=1` e `QUASAR_BCN_EXTREME_MEMORY=1` também selecionam RADV, para que os novos perfis não sejam ignorados pelo shim. Os seletores aceitam `0` ou `1` e precisam ser definidos antes de abrir o Vulkan.

Os perfis de fidelidade, memória baixa e memória extrema mudam apenas o carrier BC7 no Xclipse 940; BC4/BC5 continuam seguindo `QUASAR_RAM`. Se mais de um perfil estiver em `1`, fidelidade prevalece; entre os dois perfis compactos, memória extrema prevalece. A tabela completa e as perdas dos carriers ASTC8/ASTC12 estão em `quasar/docs/bcn-memory-profiles.md`.

A 0.4.9M usa como payload o `payload/vulkan.samsung.so` do ZIP BCnShim v1.0.12 enviado pelo usuário (3.356.456 bytes, SHA-256 `f6d7551e3578bf8a5a0e1f9a84d3e1060a52bc6a3b6f88ded8b1b3a632353780`). Ele é ARM64 e exporta o objeto HAL `HMI`; seu hash difere do payload pinado anteriormente no PR #10. O ZIP final continua com somente `meta.json` e `vulkan.quasar.so`. Este payload novo passou por verificações estáticas e de empacotamento, mas não foi carregado num aparelho nesta sessão.
