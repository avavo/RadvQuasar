# Candidata AJ para A55

O Control apresentou artefatos gráficos no Machlator com Quasar AH. Pokémon
Legends: Z-A no Peanuts chegou a 30 FPS antes de apresentar esperas de fence e
queda a cerca de 0,2 FPS. Os logs não identificam o comando causador.

A AJ desativa DCC em imagens comuns da Xclipse 530, conservando layouts com
modificador DRM explícito. O objetivo é testar se a compressão de cor contribui
para os dois problemas. A documentação do JimVulkan associa DCC a corrupção
em alguns jogos, mas não comprova que seja a causa nestas sessões. Esta
alteração pode aumentar o uso de memória e a largura de banda.

O build ARM64, o pacote ZIP e as cinco suítes no host passaram. Não há A55
conectado, portanto as duas correções ainda precisam de teste nos jogos. O
aviso do Machlator sobre views de formatos diferentes permanece uma hipótese
independente. A AJ inclui as alterações anteriores da AI para a Xclipse 920.
