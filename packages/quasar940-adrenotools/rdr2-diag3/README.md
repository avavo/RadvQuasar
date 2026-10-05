# RDR2 diag3 — primeira captura de timeout

Base: geom2 + recorder + guard de disponibilidade do [diag2](../rdr2-diag2/README.md).
**Diagnóstico, não correção do hang ou do ERR_GFX_STATE.**

Banner: `READY version=rdr2-diag3 baseline=0025`.

O recorder anterior podia observar timeouts repetidos sem salvar a captura
forense, pois o jogo continuava sem uma nova falha de API. Este addon reage
ao primeiro aumento de `GTO_S` desde a inicialização do processo. Salva o
histórico de submits/sync/BO/VA, estado dos contextos/dependências e cópias
CPU dos IBs recentes; não exige que o jogo chegue ao DEVICE_LOST.

As cópias são feitas enquanto o chamador ainda possui os command buffers,
nunca lendo um BO já destruído. Limites: primeiro e último IB de cada CS,
prefixo de até 64 KiB por IB, orçamento total de 16 MiB no processo,
histórico de 64 submits por ring. No dump são mantidos os últimos 16 CS por
ring, com VA/tamanho/truncamento explícitos. IBs encadeados, shaders e
conteúdo geral dos recursos **não** são capturados automaticamente.

Também salva o BPMD bruto que o ioctl Samsung disponibilizar (até 64 MiB,
uma gravação bem-sucedida e até três tentativas). É uma consulta ao vivo,
não garantia de snapshot exato antes do reset. A fonte de kernel auditada
desabilita seções experimentais de BO/VM/ring; não presumir que o BPMD do
aparelho incluirá essas seções ou identificará sozinho o job culpado.
`GTO_S` e registradores são globais, compartilhados com outros clientes.

Arquivos `quasar-rdr2-diag3-<pid>-*.log/.bin` são privados, em
`QUASAR_DIAG_DIR`, `TMPDIR` ou `HOME`. Escrita binária usa permissão 0600,
criação exclusiva e recusa symlink. Falha de captura é registrada, nunca
convertida em sucesso de submit. Sem diretório acessível, o logcat continua
disponível, mas os arquivos binários podem não ser gravados.

Não ativa `RADV_DEBUG=hang`, split de command buffers, espera por submit,
mutex entre filas ou breadcrumbs GPU. Há overhead de CPU/cópia/escrita;
portanto esta build não serve como medição de desempenho sem diagnóstico.
Não aumenta timeout, não mascara erros e não muda shaders/PM4 de produção.

## A/B solicitado

Comparar **somente** este pacote com o `XclipseOld920.zip` enviado pelo
usuário, no mesmo launcher/contêiner/save, mantendo Vulkan e as configurações.
Primeiro abrir o diag3 no trecho de gameplay que reproduz a queda para 1–0 FPS.
Avisar quando reproduzir e manter ADB enquanto a captura é salva. Encerrar
pelo launcher antes de selecionar o 920 old; separar os logs de cada sessão.
O 920 old não possui este recorder: nesse controle usamos Wine/logcat e os
contadores/memória acessíveis por ADB. Não promete captura interna equivalente.

O reproducer `vk-stall-probe grow` permanece suspenso após o reboot sem
resultado. Não é parte deste teste e não deve ser repetido.

Replay:

```powershell
python quasar/scripts/verify-diag-addon.py <mesa-source> <fresh-report.json> --addon rdr2-diag3 --production-count 25
```
