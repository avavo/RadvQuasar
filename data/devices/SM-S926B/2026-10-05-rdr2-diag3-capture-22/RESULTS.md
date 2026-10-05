# RDR2 diag3 — build, controle e entrega

Data: 2026-10-05. **Diagnóstico executado e captura salva; Quasar FAIL por
hang; causa inicial OPEN. Controle 920 old bloqueado na inicialização.**
Não constitui correção do timeout/1–0 FPS.

O usuário pediu um ZIP para obter evidência melhor e enviar também o
`XclipseOld920.zip` para um A/B. Ambos foram enviados ao Download do S926B;
o transporte foi verificado por hash no aparelho. Nenhum outro pacote 920
foi auditado ou modificado. A comparação ainda depende das duas execuções.

## Composição e captura

Geom2 (0001–0025) + recorder diag3 histórico + rebase da identidade 0025 +
guard de disponibilidade do diag2 + `first-timeout-capture.patch`.
Banner `READY version=rdr2-diag3 baseline=0025`.

O novo trigger é o primeiro aumento de GTO_S desde START. Não requer falha
de API ou DEVICE_LOST. Salva history/lifetime, contexto/dependências e
prefixos CPU dos IBs primeiro/último dos submits recentes, copiados durante
o submit enquanto os command buffers estão sob posse do chamador.
64 KiB/IB, orçamento de 16 MiB/processo, 64 CS/ring no histórico e últimos
16 no dump; arquivos não representam captura completa de IBs encadeados,
shaders, descriptors ou texturas. Truncamento tem campo explícito.

O BPMD bruto disponível é salvo uma vez, com limite de 64 MiB e até três
tentativas. Revisão adicional da fonte `sgpu_bpmd.c`/`amdgpu_kms.c`: o ioctl
faz **consulta ao vivo**, com locks/power management do kernel, não lê um
arquivo congelado automaticamente no primeiro TDR. Seções BO/VM/ring são
desativadas por `SGPU_BPMD_ENABLE_UNVERIFIED=false` na fonte disponível.
Logo, os conteúdos disponíveis no firmware e sua relação temporal com o
reset continuam OPEN; GTO/registradores são globais e não provam culpabilidade.

Nenhum split de CB, waitidle por submit, mutex entre filas, breadcrumbs GPU,
alteração de timeout ou compilador novo. Há overhead CPU de cópia/escrita.
Permissões binárias 0600, O_EXCL/O_NOFOLLOW; falhas de gravação ficam no log.
O coletor suporta o banner novo e salva os `.bin` privados com tamanho/hash,
rejeitando caminhos fora do aplicativo, traversal e gravações incompletas.

## Validação efetuada

- Build NDK r29 / API34: PASS; ICD empacotado com `llvm-strip --strip-unneeded`.
- Replay: 25 patches + 4 addons, 117 arquivos PASS; [relatório](replay-rdr2-diag3.json).
- Host: 66 testes focados PASS, incluindo 19 do pacote/progresso/coletor.
- Controle recorder no S926B: PASS, 12 bytes exatos, errno preservado,
  dump do ring e lifetime; **gpu_submitted=0**.
- GHG/GPF/GTO/GCF/GRH/GRF permaneceram zero na etapa sem workload GPU.
- Antes do jogo, trigger com TDR/prefixos reais/BPMD estavam NOT TESTED;
  a execução posterior confirmou a captura abaixo.
- Nenhum teste de reboot/grow foi repetido; `grow` permanece suspenso.
- Não repetimos nem transferimos as 220 cenas para esta build diagnóstica.
- Fonte/build de produção restaurados após preservar o pacote; replay
  geom2 25 patches/109 arquivos PASS. Navegação sem links quebrados.

## Pacotes enviados

`AMD_RADV_Quasar_v0.2.5_rdr2_diag3.zip`: 4.414.274 bytes,
SHA256 `d0213f1a4d2f7960d1b1eb48163432a3e91b35f9be0018199de71ae8c8325b7b`.
ICD: 18.306.152 bytes,
SHA256 `c11ed974285fc0b756b2e2139e92a9905be31cfceee7d46e345d5651ef1cb622`.

`XclipseOld920.zip`: cópia exata do pacote do usuário, 10.589.725 bytes,
SHA256 `91f678363a754372bb43f381d48dd78e63299e39f8f9b9c76902f6272af82cf4`.
Não foi reconstruído, renomeado ou corrigido.

O coletor ADB foi iniciado antes do teste, rótulo `rdr2-diag3-ab-20261005-01`,
com amostragem por 2400 s. Logs/capturas integrais continuam privados em
`quasar/build-*`. Separar os PIDs e janelas das duas variantes; antes de
trocar driver, salvar o diag3 e encerrar o jogo pelo launcher.

Às 13:05:22 o RDR2 (PID 15466) registrou o banner exato `rdr2-diag3`.
Na checagem inicial os submits progrediam e GTO/GPF estavam zero; isso não
é PASS de estabilidade e não substitui a reprodução do trecho de gameplay.
## Execução real do diag3

Captura privada `build-memsync-capture-rdr2-diag3-firstfault-20261005-01`:
PID 15466, 327 amostras / 327,486 s observados. GTO 0→9 e GPF 0→1 nesse
snapshot; fim da sessão observado pelo sampler: GTO=27, GPF=1, GHG=28.
Não somar snapshots sobrepostos nem transferir esses counters ao controle.

- **PROVEN recorder:** FIRST_TIMEOUT pegou 0→1; 65 blobs recuperados com
  tamanho/hash, zero indisponíveis: 64 prefixos de IB e um BPMD de 772.168 bytes.
- Primeiro CS pendente: **12707**, depois de 12706 concluído. STALL aos
  2265 ms com `qwait=0`; ambas as cópias dos fences de entrada sinalizadas.
  Preamble 96 bytes e main IB 59.616 bytes completos nessa cópia; IBs
  encadeados continuam não capturados. Não prova qual draw é culpado.
- BPMD v1.4: 1594 pacotes, sem bytes finais sobrando; 53 REG, 1536 INDEXED_REG,
  3 MULTI_READ_REG, firmware e footer. **Sem BO/VM/RING**, consistente com o
  limite da fonte disponível. Consulta ao vivo, não snapshot pré-reset garantido.
- Destruição posterior de preâmbulos referenciados por CS pendente (14306/14308)
  precede page fault no endereço baixo de 48 bits `0x80010fd4c000`, antigo
  preâmbulo. Repete a pista de lifetime **SUPPORTED**, não causa do primeiro TDR.
- Há pressão de memória/swap na série temporal, mas não prova OOM como
  causa. Nenhuma guarda foi removida nem timeout mascarado.

## Controle 920 old — falhas de abertura, não gameplay comparável

Tentativa 13:13 com DXVK 2.7.1: o adapter é recusado por ausência de
`VK_KHR_maintenance5`, seguida de falha de DXVK. Tentativa seguinte, 13:14
com DXVK 2.3.1, passa dessa etapa, mas aborta com exceção não capturada:

```text
unrecognised option 'SCOption_DISABLE_OPTIMIZED_WATERFALL_LOOPS'
```

Não houve novo GTO durante essa abertura; processo 5324 encerrou antes da
captura de maps, então **não** há confirmação por maps do ICD desse PID.
O ZIP enviado é o Samsung 920 proprietário antigo (`vulkan.samsung.so`),
não um build RADV. Logs completos e wrapper real foram preservados privados.

O wrapper efetivamente instalado contém `WRAPPER_SC_OPTIONS`, as três
opções waterfall e os caminhos de `AMD_SC_OPTIONS` default/on/custom/off,
incluindo `disabled by WRAPPER_SC_OPTIONS=0`. Isso sustenta a incompatibilidade
entre as opções que ele injeta e o compilador antigo. Desativação via variável
é **próximo controle, NOT TESTED**; nenhuma configuração foi alterada aqui.
Se `AMD_SC_OPTIONS` estiver definido externamente, o wrapper conserva esse
valor: remover essas opções manualmente também pode ser necessário.

As versões de DXVK diferiram nas duas tentativas do controle. O log mais
recente também inicializa vkd3d-proton para RDR2; confirmar a API usada no
gameplay antes de chamar o próximo teste de A/B equivalente em Vulkan.
Comparação de estabilidade/causa entre os dois drivers permanece **INCOMPLETE**.

[Guia do pacote](../../../../packages/quasar940-adrenotools/rdr2-diag3/README.md) ·
[Estado anterior](../2026-10-05-rdr2-sync-ab-21/RESULTS.md).
