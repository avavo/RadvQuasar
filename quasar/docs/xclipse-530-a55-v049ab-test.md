# Quasar v0.4.9AB no Galaxy A55

## Evidência do jogo

O log `0100F43008C44000-20261215-092033.log` identifica o SM-A556E e a
Xclipse 530 TITAN. O nome do pacote registrado pelo launcher termina em `X`.
O log registra cerca de 32,7 fps inicialmente. A partir da fence 367 aparecem
esperas de 2 s repetidas, com submissões divididas em 11 partes. O contador
avança ao longo da execução e o log depois registra a suspensão da janela.
Não há uma causa única demonstrada para essas esperas no log.

## Alteração experimental

Para a 530, as consultas Vulkan passam a usar a sequência de sincronização
de PS e CS e de invalidação de L2, VMEM, CB e DB usada na fonte local de
referência do JimVulkan. Essa fonte associa a espera isolada de bottom-of-pipe
ao retorno de congelamentos no A55. As demais GPUs mantêm o caminho anterior.
O suporte BCn existente permanece ativo. A alteração é uma hipótese para o
teste do jogo e ainda precisa de validação no A55.

## Pacote e verificações

- [ZIP AB](../../dist/RADV_QUASAR_v0.4.9AB_A55_TEST.zip)
- [Manifesto](../../dist/a55-query-v049ab/manifest.json)
- SHA-256 do ZIP `93c02ea2747981d2b4311754d6feafa988445c43c82e28112602659e106a2bf3`
- Build Android ARM64 ThinLTO concluído. Arquivo ELF e integridade CRC do ZIP
  verificados. Nenhum aparelho estava conectado via ADB para testar o jogo.

O teste deve confirmar o nome `Quasar RADV v0.4.9AB A55 Test` no launcher e
comparar as fences e a taxa de quadros na mesma cena. Se a espera voltar,
um dump RADV do ponto de parada pode identificar o comando pendente.
