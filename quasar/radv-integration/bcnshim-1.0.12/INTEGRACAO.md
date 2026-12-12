# Integração experimental do PR #10

O [PR #10](https://github.com/avavo/Quasar/pull/10) adiciona uma cópia parcial da árvore do Jim e o BCnShim v1.0.12 como binário. A árvore do PR compartilha 1.750 de 1.756 arquivos comparáveis com o commit `1fb017bd`; as alterações específicas do PR são a restrição à 940, identidade e aliases de configuração. O Quasar atual mantém seu próprio Mesa, as correções posteriores e o significado existente das opções `QUASAR_*`.

O componente de Kirimu é distribuído como binário no PR; sua proveniência e hash estão em `PROVENIENCIA.md`. Não há fonte do shim no PR. `quasar/scripts/package-bcnshim.py` monta um ZIP AdrenoTools novo a partir de um ZIP do Quasar, colocando o shim antes do driver e o trailer `BCNREAL` no fim, como no PR. O SHA-256 do shim, a arquitetura, o trailer e o ZIP gerado são verificados. O pacote original permanece disponível sem o shim.

Em 12/12/2026, no Galaxy S24+ / Xclipse 940, a combinação com a biblioteca stripped da 0.4.9i abriu pelo HAL `HMI`. RGB96 e BC1 `tight` passaram. O BC7 `tight` não passou na tolerância de 1/255 da referência de CPU: 15.462/16.384 pixels diferentes, erro máximo 171/255. No mesmo teste, a 0.4.9i sem shim e com seu modo comprimido padrão também falhou (14.971 pixels, máximo 215/255); com `QUASAR_BCN_COMPRESSED=0` sem shim, passou exatamente. Esses resultados são específicos desse padrão e não provam desempenho ou qualidade em jogos.

O PR também remapeia nomes `QUASAR_BC7_ASTC_8X8` e `QUASAR_BC7_ASTC_ONLY` para outro carrier. Aqui eles continuam com a semântica que já tinham, para não alterar o perfil de memória existente. O binário BCnShim é opcional e não foi validado com RDR2; ele não é uma correção comprovada do travamento S2MPU.
