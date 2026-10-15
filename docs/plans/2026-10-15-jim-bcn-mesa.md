# Plano para 15/10/2026 — JimVulkan, BCn e fonte Mesa

Registrado em 14/10/2026 a pedido do usuário. Trabalho planejado para amanhã; nenhuma migração ou alteração do driver foi iniciada por este registro.

## Diretriz do usuário

1. Colocar no Quasar o que ainda falta em comparação com o [JimVulkan/radv-xclipse](https://github.com/JimVulkan/radv-xclipse), partindo da auditoria e conferindo a fonte dele durante a implementação.
2. Confiar muito mais na implementação BCn do Jim como referência principal e **substituir a implementação BCn própria pela lógica dele**, adaptando a integração necessária para a Xclipse 940. Essa decisão muda a prioridade anterior de substituir a lógica herdada por implementações próprias nessa área. Preservar a atribuição e as licenças da origem.
3. Passar a manter a **fonte Mesa diretamente no repositório do Quasar**, com as mudanças aplicadas nessa fonte, em lugar de depender de patches sobre um checkout externo como forma principal de manutenção. Preservar o histórico dos perfis e as evidências existentes.
4. **Atualizar a base/versão do Mesa.** Escolher e fixar o commit de destino ao começar o trabalho, verificando o upstream então disponível; a versão exata ainda não foi escolhida.

## Ponto de partida

- Entrega local atual: v0.3.1, perfil `magellan-quasar4-own-residual`.
- Base atual: Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, 26.3.0-devel.
- Referência Jim conferida nesta auditoria: `e4b202ed06e1cf0170d436e01b0ff633036de7d6`. Conferir novamente a ponta do repositório ao retomar.
- [Revisão dos 11 commits](../../reports/audits/jimvulkan-11-commits-20261014/README.md): distingue mudanças já equivalentes, candidatos e limitações da evidência.
- Candidatos relevantes: fallback wave64, política de buffers Android GPU-only, carriers/uploads BC e diferenças de RT/offsets que exigem ensaio na 940.
- BC4 UNORM no alpha de BC3, com swizzle R←A, está confirmado no Jim; o Quasar atual usa R8. O truque não foi integrado. BC4 SNORM exige seu caminho próprio.
- A causa das manchas/texturas em jogos continua aberta. Comparar a integração BCn e as sequências reais de upload/estado; não registrar a troca de BCn como correção comprovada antes de testá-la.

## Continuidade autorizada

Quando o trabalho for retomado, seguir estes objetivos e as preferências acima. A instrução anterior continua válida: se o ADB desaparecer, continuar fonte/build e os próximos pontos, marcando apenas a validação GPU dependente do aparelho como pendente. Não encerrar o trabalho apenas pela perda do ADB. Relatar separadamente o que foi implementado, compilado e realmente testado.

Este arquivo é uma anotação de planejamento; não agenda execução automática nem notificação.
