# BCnShim payload recebido

O ZIP recebido foi `BCnShim-v1.0.12.zip` (SHA-256 `92518d199784c803a47b1e091a06be1c90f443a108fb2f5f1cf9967190bfdccb`). O payload usado na 0.4.9M é `payload/vulkan.samsung.so`: 3.356.456 bytes, SHA-256 `f6d7551e3578bf8a5a0e1f9a84d3e1060a52bc6a3b6f88ded8b1b3a632353780`.

Verificações estáticas: ELF64 little-endian AArch64, dependências Android compartilhadas e exportação `HMI`. A versão do módulo e o autor aparecem em `module.prop` como `v1.0.12` e Kirimu. O payload difere do binário do mesmo número de versão pinado anteriormente em `PROVENIENCIA.md`; esta release usa o arquivo do ZIP recebido. O conteúdo do módulo foi tratado como dado: seus scripts e executáveis não foram rodados. Não houve teste em aparelho desta cópia.
