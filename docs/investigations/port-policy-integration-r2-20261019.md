# Segunda rodada de integração do port — 19/10/2026

Registro histórico da segunda build. O fonte atual usa a
[terceira rodada](port-policy-routing-r3-20261019.md) e seu perfil próprio.

Esta rodada aprofunda os 180 trechos restantes da
[primeira revisão](port-policy-reimplementation-20261019.md). A classificação
anterior agrupava decisões de software com os campos obrigatórios que elas
preenchem; a interface pública pode permanecer igual enquanto sua implementação
é reorganizada.

## Implementação

| Área | Mudança |
| --- | --- |
| Dispositivos DRM | `quasar_device_accepts_drm` reúne nó render, barramento PCI/plataforma e vendors AMD/virtio. O callback mantém a rejeição antecipada sem acessar dados PCI quando o nó render está ausente. |
| Identificação | O contrato Quasar normaliza a família MGFX para identificação compatível e preserva a revisão especial da 940 como fallback. As faixas AMD de revisão continuam iguais. |
| Capacidades | Uma máscara separa formatos nativos dos convertidos para BC/ETC2/ASTC. O conjunto de lowerings geométricos alimenta o anúncio das três extensões NV; os lowerings e valores anunciados permanecem iguais. |
| Tiling | `quasar_gpu_tiling_config` reúne valor do kernel, override assinado e reset dos dispositivos compute-only. Valores negativos continuam significando ausência de override. |
| Buffers | Devolução e reaproveitamento usam a mesma elegibilidade, preservando exclusões de imports, sparse, virtual e replay. A finalização do cache hit reúne domínio, prioridade e saída. Imports por ponteiro e FD compartilham a inicialização de propriedade/residência sem alterar os handles e a contabilidade de memória. |
| Cache | A política combina Android, desativação na build e presença de diretório privado. Variáveis explícitas, validação do usuário e a precedência das opções Mesa permanecem na integração. |

O comparador contextual passa de **180 para 155 linhas em 40 arquivos**.
Quinze linhas anteriores foram substituídas. Dez continuam no fonte e apenas
deixaram de integrar um bloco contado pelo detector, incluindo comentários,
retornos comuns e diretivas. O relatório registra essa diferença por linha;
não considera as 25 ausências como 25 implementações reescritas nem como
medida de autoria independente.

## Validação no host

O runner extrai os corpos anteriores e atuais de detecção DRM, cache,
devolução/reaproveitamento de BO, identificação e tiling, além das expressões
reais de capacidades. Dependências externas são simuladas; enums de flags de
BO e faixas de revisão AMD vêm do fonte real.

Oito configurações combinam Android ligado/desligado, cache desativado ou não
na build e virtio ligado/desligado. Cada configuração passa em:

- 5.242.880 combinações de barramento, nós e vendor, além da rejeição com
  ponteiro PCI nulo e nó render ausente;
- 96 decisões de cache, 64 combinações de formatos e as três extensões NV;
- 2.304 casos de identificação e 163.840 de tiling;
- 57.344 devoluções e 131.072 tentativas de reaproveitamento de buffers;
- 96 estados de importação, preservando os demais campos do objeto.

O pool real passa em 160.000 ciclos concorrentes, 20.000 trims, isolamento de
proprietários e fechamento concorrente. O teste de fingerprint/cache, a suíte
de contratos da plataforma e as comparações anteriores de clear/PM4 também
passam. Esses resultados cobrem equivalência funcional sob as dependências
simuladas; não medem desempenho de jogo.

## Build e controles nativos

A build final passou em 874 etapas e teve os 13.023 inputs verificados depois
da compilação. A biblioteca stripped tem 18.149.176 bytes e SHA-256
`5da3f1fc529c286c5dbc7a6d0056e0258494b40dad03936d64fb4d7595a593e8`.
Uma compilação anterior foi interrompida antes de produzir biblioteca para
preservar a rejeição antecipada de dispositivos sem nó render; a build final
usou diretório novo e o perfil definitivo.

As 19 execuções USB no SM-S926B/Xclipse 940 passaram, comparando com a
biblioteca da primeira rodada de SHA-256
`f79778204b538fbf6881ef9191f6c4d884a08e5adbb4b0c6f5b4fd5fe764d94b`:

- nove controles de clear, frontface, compute/shared arrays e upload/leitura de
  imagens, incluindo clear da candidata com a otimização desligada;
- query de capacidades por versão: 317 linhas de features, extensões, formatos
  e filas idênticas;
- dump por versão: 153 valores core/Vulkan 1.1–1.4 idênticos;
- UUID do cache por versão: idêntico, com quatro submits vazios concluídos;
- exportação/importação DMA-BUF por versão: fill/copy/readback e guardas passam;
- render por versão com `MESA_SHADER_CACHE_DISABLE` ausente e diretório privado
  novo: três entradas de shader foram produzidas em cada cache.

Os seis contadores de falha da GPU permaneceram em seus valores iniciais.
Temperaturas registradas: GPU entre 32 e 34 °C; bateria de 31,1 a 31,2 °C,
carregando de 38% a 39%. Não houve limite de pausa térmica/bateria. O runner
carregou as bibliotecas diretamente, preservando a seleção no Winlator e a VPN.

O teste nativo de importação cobre DMA-BUF. A inicialização de imports por
ponteiro foi comparada no host; não se afirma teste nativo dedicado desse
caminho. Criação de arquivos de cache não mede latência de cache hit ou economia
de RAM. Jogos, FPS e CTS completo continuam fora do escopo.

[Relatório, build, comparação contextual e logs nativos](../../reports/audits/quasar-port-policy-r2-20261019/README.md).

## Reprodução e escopo

Use explicitamente o perfil
[vendored-mesa-port-policy-r2-20261019](../../quasar/radv-integration/vendored-mesa-port-policy-r2-20261019/source.json),
com 13.023 inputs, seguindo o [guia de build](../../quasar/BUILDING.md).
O perfil anterior é histórico e exige restaurar seus inputs para recompilação.

`test-port-integration.py --baseline DIRETORIO --zig CAMINHO --output NOVA_SAIDA`
compara os quatro arquivos Mesa dentro de um snapshot anterior: `ac_gpu_info.c`,
`radv_physical_device.c`, `radv_amdgpu_bo.c` e `disk_cache_os.c`, mantendo seus
caminhos desde a raiz. A execução registrada usa o snapshot da primeira rodada.
Os mesmos trechos também estão no commit `7e6e778bf3f518d2eeab4f1330707679e642e83a`;
as mudanças da primeira rodada em outras funções não integram essa comparação.

Não há mudança dos defaults BCn, correção nova dos defeitos de Zelda ou solução
das pendências de alias parcial do MM r2 nesta refatoração. Não foi feita uma
repetição completa de CTS ou de todos os testes históricos.
