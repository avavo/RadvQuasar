# Auditoria do pacote de Soula `quasar940-p71e.zip` (2026-10-01)

Snapshot da auditoria **anterior à implementação**. Depois dela, por pedido
do usuário, o comportamento foi integrado como 0017, preservando RMILAYOUT.
Estado vigente: [P71f e regressão](../2026-10-01-p71f-memory-fix-01/RESULTS.md).

> Depois, o PR #4 publicou a fonte original como referência e o resultado
> de TestD3D x86 55–60 fps em auto com p71e no S721B. Ganho atribuído ao fix
> portado no 0017, sem medição de FPS deste no S926B. As notas abaixo sobre
> fonte ausente e FPS não medido descrevem o momento desta auditoria do ZIP,
> não o estado global posterior. [Revisão vigente](../../../../quasar/docs/p71e-source-review-20261001.md).

**O fix de política de memória existe no binário recebido, mas não está na
série 0001–0016 versionada. Comportamento de API PROVEN no SM-S926B; ganho de
FPS em Wine/WoW64/32 bits NOT TESTED nesta sessão.** O usuário reabriu esta
checagem específica depois de adiar a investigação geral de 32 bits do P7.2.

Não houve mudança em Mesa/ICD nem instalação no GameNative/Winlator. Driver
extraído somente para scratch e `/data/local/tmp/`; testes como shell,
Android 16, SELinux Enforcing, sem root, sem submit GPU.

## Artefato

Origem fornecida pelo usuário: `C:/Users/usuario/Downloads/quasar940-p71e.zip`.

| Item | Identidade |
| --- | --- |
| ZIP | 4,204,158 bytes; SHA-256 `3f77cc2254166766e7f0e14d0fd6a0198670d38cde4b684fb6485634f9406e40` |
| `vulkan.quasar.so` | 18,259,976 bytes; SHA-256 `10e9b027257b5db86bdd049490781b0004ecaefe4f70562fe5b9fdf3dc5a2b5e` |
| ELF | ELF64 AArch64, Android API34 / NDK r29; build ID `07335d7937aba54ae43ad2fda6bb4e28585b1e11` |
| Metadados | Quasar940-P71e; descrição menciona rejeição de dma-bufs estrangeiros para auto usar opaque |

O pacote só fornece metadados e binário stripped, sem fonte/diff. Sua base
exata e a versão completa do toolchain não estão fixadas no ZIP. Não se
afirma reprodução byte a byte. [Metadados](meta.json), [inspeção ELF](raw/elf.txt).
O binário não foi adicionado ao Git.

## A/B de política no S926B

[`vk-p71e-memory-audit.c`](../../../../quasar/tools/vk-p71e-memory-audit.c)
reutiliza somente a inicialização do probe AHB histórico, sem alterar esse
arquivo. Aloca FDs reais dos heaps como shell, consulta seu exporter em
`/proc/self/fdinfo`, consulta memoryTypeBits e testa exports nativos de 64 KiB.
Buffer external/dedicated correto para cada handle type. Nenhuma importação
GPU/performance, submit, Wine, ou mapping abaixo de 4 GiB é reivindicado.

| Operação | Nosso 0016 (aa5c4c96…) | p71e recebido (10e9b027…) | p71e com override=1 |
| --- | --- | --- | --- |
| DMA_BUF de system-uncached | SUCCESS, bits=0x22, host-visible=0x22 | INVALID_EXTERNAL_HANDLE (-1000072003), bits=0 | SUCCESS, bits=0x22 |
| DMA_BUF de system | SUCCESS, bits=0x22 | INVALID_EXTERNAL_HANDLE, bits=0 | SUCCESS, bits=0x22 |
| FD DMA_BUF exportado pelo próprio driver (`exp_name=drm`) | SUCCESS, bits=0x22 | SUCCESS, bits=0x148, host-visible=0 | SUCCESS, bits=0x22 |
| OPAQUE_FD host-visible: allocate + get handle | SUCCESS / SUCCESS | SUCCESS / SUCCESS | SUCCESS / SUCCESS |
| AHB export host-visible | SUCCESS | OUT_OF_DEVICE_MEMORY (-2) | SUCCESS |
| rmi_vendor_layout padrão | **1** | **0** | **0** |

Override: `RADV_XCLIPSE_IMPORT_HOST_VISIBLE=1`. Todos os quatro processos
(incluindo stock) terminaram com exit=0 e `memory_policy_audit=COLLECTED
gpu_submitted=0 fps_proven=0`. As recusas do p71e são dados de política, não
falhas do coletor. [Atual](raw/final/current-0016.log), [p71e](raw/final/p71e.log),
[override](raw/final/p71e-override.log), [stock](raw/final/stock.log).
`raw/final/` usa o probe do manifesto final; os quatro logs de raiz são a
primeira execução da mesma fonte antes de uniformizar o link com o script.

No stock, foreign-FD query retorna bits `0xeaea`, sem host-visible; os testes
de export foram SKIP por nenhum tipo host-visible nos requisitos dos buffers
externos deste fixture. Não interpretar esses SKIPs como prova de que stock
não suporta opaque/AHB em todos os usos.

O p71e imprime a mensagem de recusa antes da consulta do winsys. A reversão
com override, a rejeição dos dois exporters e a aceitação de `drm` demonstram
que não é somente uma string morta ou um nome de pacote.

## Estava no código antes desta auditoria?

**Não.** Conferidos os patches 0001–0016 do repositório e a árvore Mesa
reproduzida deles, `e1f3f372` + série:

- `radv_device.c:1949` (`radv_GetMemoryFdPropertiesKHR`) segue direto para
  `buffer_get_flags_from_fd` e não lê exporter nem bloqueia dma-buf estrangeiro.
- `radv_device_memory.c` não tem o gate p71d de import/export host-visible.
- `radv_physical_device.c/.h` não têm `memory_types_import`/
  `RADV_XCLIPSE_IMPORT_HOST_VISIBLE` usados pela política p71d/p71e.
- `radv_android.c:434` não aplica a máscara correspondente a AHB memoryTypeBits.

Existe [um informe da outra árvore](../../../../quasar/docs/level2-20260929/informe-opus-wrapper-auto.md)
descrevendo esses deltas; isso não significa que os deltas entraram na série
ativa. A numeração do ZIP é diferente: o nosso **0016 é RMILAYOUT**, enquanto
o pacote p71e ainda imprime `rmi_vendor_layout=0` por padrão. Não substituir
ou renumerar nosso 0016 por esse ZIP como se fossem builds equivalentes.

## Dá para reproduzir?

**O comportamento, sim:** foi reproduzido no aparelho e pode virar delta
separado **0017+**, preservando o 0016/RMILAYOUT e os fixes gráficos.
Reconstrução funcional precisa dos dois componentes, não só da recusa de FD:

1. Base p71d: mask de tipos permitidos para importação, gate host-visible em
   import/export e propriedades AHB coerentes; override explícito.
2. p71e: ler `exp_name:` antes de PRIME import, aceitar exporters nativos
   (`drm*`/`amdgpu*`/`sgpu*`), recusar estrangeiros/identidade não verificável
   com INVALID_EXTERNAL_HANDLE; preservar opaque.
3. A/B com este fixture, opaque/AHB/WSI real, Nível 1 e ABI/P6; somente então
   medir Wrapper auto em jogos 32-bit e comparar com opaque forçado.

Esse mecanismo **faz o Wrapper abandonar dmaheap e AHB para usar opaque**;
não torna memória importada mais rápida nem amplia o compilador/ISA. A
consequência no Wrapper é inferida do fluxo já analisado no informe, não
observada nesta rodada nativa. Não declarar correção de todos os jogos,
Winlator em geral, CTS, ou FPS apenas pela presença do filtro.

Para uma reprodução fiel da implementação original, solicitar a Soula o diff
**p71d + p71e**, base SHA e opções de build. Sem essas fontes é possível
reconstruir o mecanismo e validá-lo, mas não garantir a identidade de todo o
binário nem recuperar todos os seus deltas por metadados. Esta solicitação foi
auditoria/viabilidade; nenhuma integração especulativa foi feita no driver.

## Reprodução da auditoria

Build: `quasar/scripts/build-p72-audit.ps1 -MesaSource <Mesa-aplicado>` também
compila `vk-p71e-memory-audit` com warnings-as-errors. [Manifesto](build-manifest.json).
Extrair somente a entrada exata `vulkan.quasar.so` do ZIP, verificar hash e
enviar driver/probe para um diretório isolado em `/data/local/tmp/`.

```sh
chmod 755 vk-p71e-memory-audit
./vk-p71e-memory-audit /data/local/tmp/quasar-p71b/icd_p71b_0016.so
./vk-p71e-memory-audit ./vulkan.quasar.so
RADV_XCLIPSE_IMPORT_HOST_VISIBLE=1 ./vk-p71e-memory-audit ./vulkan.quasar.so
./vk-p71e-memory-audit system
```

Não instala nem troca o driver do Android/Wrapper. [Hashes/códigos finais](raw/device-hashes-final.txt).
