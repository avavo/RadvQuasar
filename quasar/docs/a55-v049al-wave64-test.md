# Xclipse 530 — Quasar v0.4.9AL

## Log de Pokémon Legends: Z-A

O log `0100F43008C44000-20261215-131344.log` confirma o Quasar AJ no A55.
A fence 368 não sinalizou em 6,1 s. A submissão 367 havia levado cerca de
5,9 s entre ser tomada e ser registrada por completo. O trace mostra dez
partes enviadas da submissão 368 e nenhuma concluída na observação do stall.
O Peanuts encerrou após detectar a falta de progresso. O aviso de cópia de
`VkFormat 130` também aparece e sua relação com a fence não foi demonstrada.

O log anterior com AH já apresentava espera de fence. A troca de política
de DCC na AK ainda não foi validada no aparelho. O relato de erros visuais
no outro jogo precisa do log correspondente para comparação direta.

## Alteração da AL

Na revisão `1fb017bd6f` do [JimVulkan](https://github.com/JimVulkan/radv-xclipse),
o compilador evita `v_permlane64_b32` para a ISA híbrida e usa uma alternativa
com leitura de lanes. O Quasar já possuía essa alternativa para a Xclipse 940.
A AL a habilita também para a 530 e altera a identidade do cache de pipelines
da 530. A política de DCC restaurada na AK permanece ativa.

O teste no host da política ISA passou em 1.024 casos. A biblioteca Android
ARM64 e o ZIP foram gerados e verificados no host. O caminho alternativo pode
ter custo de desempenho. A causa do crash e a correção visual seguem sem
confirmação no aparelho.
