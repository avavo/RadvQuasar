# Xclipse 530 no A55 — v0.4.9AH

## Evidência

No Control para Mac, o A55 com Machlator 0.4.12 produziu áudio e 30 FPS com
imagem preta. O usuário observou buffers abaixo de 1 TiB e seis erros
`u_gralloc_get_buffer_basic_info failed` na swapchain de seis imagens
960×540 RGBA8 com pré-rotação de 90°. O RADV anterior funcionava no mesmo
aparelho e registrava apenas o aviso de fallback gralloc.

## Revisão e alteração

Na [revisão do Jim](https://github.com/JimVulkan/radv-xclipse/blob/1fb017bd6fd0509b82f08463b89b53d05409b35f/src/vulkan/runtime/vk_android.c#L503),
a solicitação de uso de CPU para buffers lineares também abrange o A55.
O Quasar limitava essa solicitação ao A56 e ao S24. AH inclui o SoC
`s5e8845` na política e mantém os controles de uso existentes. O importador
continua recusando layouts Samsung comprimidos que não sabe interpretar.
A inferência linear também recusa os dois identificadores conhecidos de
layout 2, mesmo quando o tamanho da alocação comporta o stride.

O erro de gralloc agora registra o código de retorno, formato e contagem de
descritores. O erro observado é compatível com a hipótese de importação,
mas não comprova sozinho a causa da tela preta. O caminho de endereço baixo
permanece ativo e a ABI de cache da 530 foi atualizada.

## Verificação

O build Android ARM64, a checagem ELF, o CRC do ZIP e os testes de layout
no host passaram. O pacote de teste é
`RADV_QUASAR_v0.4.9AH_A55_LINEAR_WSI_TEST.zip`. O vídeo no A55 e o
comportamento da alocação no aparelho seguem pendentes.

No teste, confirme o nome AH no launcher e compare o mesmo cenário do Control.
Se a imagem continuar preta, capture o log com os códigos de gralloc.
Para diagnóstico por ADB, `debug.quasar_tlou_diag=1` habilita os registros
adicionais do WSI e `debug.mesa_xclipse_hnd_dump=1` registra handles.
Desative as propriedades após a coleta.
