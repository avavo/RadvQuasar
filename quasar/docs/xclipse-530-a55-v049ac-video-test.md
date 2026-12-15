# Quasar v0.4.9AC no Galaxy A55

O usuário informou que o Pokémon Legends: Z-A produziu apenas áudio com a tela
inteiramente preta. O log do AB mostra a Xclipse 530 ativa, cerca de 30 fps e
nenhuma espera de fence de 2 s. Esses contadores não confirmam pixels visíveis.

Na [fonte do JimVulkan](https://github.com/JimVulkan/radv-xclipse/blob/1fb017bd6fd0509b82f08463b89b53d05409b35f/src/amd/vulkan/radv_image.c),
o caminho de CMASK para imagens de amostra única é desativado para núcleos
com a convenção GFX11. O comentário da fonte relata amostragem preta e perda
de escritas após fast clears. O Quasar agora evita essa alocação na 530 com
`gfx11_shader_core` ativo. A correção de sincronização do AB foi mantida.
As outras GPUs e o caminho de imagens multisample permanecem inalterados.

O [ZIP AC](../../dist/RADV_QUASAR_v0.4.9AC_A55_VIDEO_TEST.zip) foi compilado
para Android ARM64 e passou na verificação ELF e CRC. O
[manifesto](../../dist/a55-cmask-v049ac/manifest.json) registra os hashes.
SHA-256 do ZIP `9f6f5858bd2a1a7609b4273ce483457d4b88b62e9e45926a49371bc5a03e18e3`.
Não havia dispositivo ADB conectado para verificar a imagem no jogo. O ajuste
continua experimental até a confirmação visual no A55.
