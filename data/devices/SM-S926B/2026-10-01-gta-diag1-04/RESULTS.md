# GTA SA: opaque/off também FAIL; diag1 para capturar a primeira falha

Nota posterior: Cuphead diag1 foi capturado e falhou com syncobj timeout;
0019 corrigiu um crash CPU distinto no probe BCn. [Entrega 0019/diag2](../2026-10-01-cuphead-pool-06/RESULTS.md).
Os estados abaixo preservam esta rodada histórica.

2026-10-01, SM-S926B / Xclipse 940, Android 16, sem root.
GameNative/Bionic, Proton 10 ARM64EC-2, DXVK 2.7.1 GPLAsync.
Mesa `26.3.0-devel`, base `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.
Produção continua **0001–0018**; diag1 é addon separado, não 0019.

## 1. Controle útil concluído, sem nova tentativa cega

Último lançamento capturado, ICD de produção **Quasar-v0.1.8-0018**:

| Evidência em gamenative.log | Linha | Hora local |
| --- | --- | --- |
| ID do pacote selecionado | 17035 | 20:30:01.858 |
| DXVK leu `dxvk.enableDescriptorBuffer = False` | 18080 | 20:30:07.837 |
| Feature efetiva `descriptorBuffer : 0` | 18274 | 20:30:07.932 |
| `Device reset` | 18839 | 20:30:41.647 |
| `D3D9DeviceEx::ResetSwapChain` | 18840 | 20:30:41.648 |
| Presenter `VK_ERROR_DEVICE_LOST` | 19137 | 20:30:53.729 |
| Submission queue `VK_ERROR_DEVICE_LOST` | 19138 | 20:30:53.730 |

ENV capturado confirma **somente a whitelist** `WRAPPER_RESOURCE_TYPE=opaque`;
o dump completo não é publicado. O intervalo de Device reset ao primeiro
device loss é **12,082 s** (12,081 s se medido da linha ResetSwapChain).
Não confundir o watchdog de conexão Steam, posterior, com fault de GPU.
Áudio continuou e imagem parou segundo o usuário; counters posteriores zeram.

Resultado: **TESTED / FAIL com opaque + descriptorBuffer=0**. Com 0018,
auto/descriptorBuffer=1 e auto/descriptorBuffer=0 também falharam na
[rodada 03](../2026-10-01-gta-import-va32-03/RESULTS.md). O lançamento
anterior 20:28:34, off/auto, foi interrompido sem loss capturado; isso não
é PASS de estabilidade. Não voltar a propor opaque/off como controle pendente.
O fix nativo 0018 continua válido; não demonstrou corrigir o hang do GTA.

Logs completos privados, em output ignorado
`quasar/build-gta-sa-opaque-20261001-2031/`:

| Arquivo | SHA-256 |
| --- | --- |
| gamenative.log | `d3c683c1275210f0613a336b1031f71b42ab5dbf8f212dd207b181b56c33ae34` |
| wine_debug.log | `693fa848287f5391ad25baff65dfa02a39ce4b21734bc84af58f81a6df0fc6fc` |

## 2. Implementação diagnóstica, não workaround

[Addon e instruções](../../../../quasar/radv-integration/mesa-26.3-devel/gta-diag1-20261001/README.md).
Nove arquivos Mesa: helper util .c/.h e meson.build; ac_linux_drm;
radv_queue; radv_amdgpu_cs; vk_device, vk_queue, vk_drm_syncobj.
Sem novas features/encodings/PM4/cache policy, sem mudar timeout ou retorno
das operações existentes. 0016/RMILAYOUT, 0017 e 0018 preservados.

Ring com 256 eventos em RAM, sequência/relógio monotônico/thread;
queue/family/index e quantidade de command buffers/waits/signals;
contexto e BO-list handle; até quatro IBs por submit com IP/ring/VA/bytes;
handles/points de sync; início/fim, retorno bruto/errno e duração.
Primeira falha despeja o ring, no máximo oito marcadores por processo;
stderr e Android logcat `QUASAR_DIAG` ERROR. O logger preserva errno.
Uma consulta de reset do contexto ocorre **somente após falha de CS submit**;
é somente leitura e também registra se a consulta foi recusada/indisponível.

Ativado por padrão nesta build; `QUASAR_DIAG=0` desativa.
`READY version=diag1 baseline=0018` prova que o logger inicializou.
Wait ordinário com `ETIME` é registrado no ring, mas não dispara fault:
pode ser polling legítimo. A materialização preexistente de sync-file tem
timeout fixo de 5 s; seu erro é registrado, sem alongá-lo ou removê-lo.

Limites: primeira falha **observada/instrumentada**, não necessariamente
causa primária. errno de alto nível pode ser residual; usar retorno e errno
capturados no syscall correspondente. Não há VM-fault ou shader culpado
garantido, nem watchdog externo: uma chamada que nunca retorna sem erro
pode deixar o ring em RAM. Processo morto abruptamente pode perder o ring.
Lock/formatting/dump têm overhead; este ICD não serve para benchmark de FPS.

## 3. Evidência disponível / ausente

| Verificação | Estado / escopo |
| --- | --- |
| Replay de produção + addon | PASS, 18 + 1 patches, 105 arquivos normalizados LF iguais à árvore compilada |
| Mesa ICD incremental, NDK r29/API 34 | PASS de compilação/link; etapa final 6/6, sem warnings C/link |
| Regeneração Meson | PASS após dependências locais; avisos de ambiente/cross Windows presentes |
| ZIP reaberto, JSON/layout/SO/ELF/dependências | PASS no host |
| Parser de resumo | 6/6 PASS: dedup, privacidade ENV, múltiplos PIDs, histórico parcial, negativos |
| Verificador do selftest nativo | 4/4 PASS no host: evidência real válida, evento faltante, canal faltante, saída indevida desligado |
| Logs reais do 0018 anterior no parser | `NO_DIAG_MARKERS`, zero faults instrumentados; negativo correto |
| Coletor PowerShell | Sintaxe e captura UID + Wine PASS no S926B; captura atual `NO_DIAG_MARKERS` |
| Selftest C multithread/errno/rate-limit | Compilação ARM64 Werror e execução CPU no S926B PASS, ligado e desligado exit 0 |
| Carregamento/execução do ICD diag1 no S926B | IMPLEMENTED / NOT PROVEN |
| GTA com diag1 / primeira falha real | NOT TESTED / OPEN |
| Regressão GPU do diag1 | NOT TESTED; não herdar o PASS GPU do 0018 puro |

O ADB perdeu o aparelho inicialmente, mas voltou antes de encerrar a rodada.
Executamos somente o selftest CPU; não se executou GPU probe com o GTA aberto,
nem reboot/root/flash/force-stop, nem se limpou logcat. A validação nativa anterior
do 0018 está preservada em seu relatório, sem ser atribuída ao addon.

Selftest ligado PID 20367: ring com sequências **147–402**, 256 eventos
monotônicos; primeira falha `selftest.synthetic`, result=-1/errno=22,
`gpu_tested=0`. O harness usa quatro pthreads e verifica preservação de errno
em init/begin/end/fault. Exatamente oito marcadores, apesar de 21 chamadas
de fault; desligado sem marcadores. Android logcat e stderr têm marcadores
idênticos. [Verificação](logger-selftest.json) · [stderr ligado](logger-on.log) ·
[stderr desligado](logger-off.log) · [Android logcat](logger-logcat.log).
Binário CPU 13160 bytes, SHA
`6435f9ee9c4700411183449e855b58a74910e927c4b5c3993bb0450d7d4e41bd`.
Diretório novo do teste: `/data/local/tmp/quasar-diag1-cpu-20261001-01`.
Não são faults de GPU/GTA. `verify-diag-logger.py` conferiu o resultado.

Coletor testado: `quasar/build-gta-diag-capture-diag1-preflight-20261001-02/`,
logs privados ignorados. Resultado `NO_DIAG_MARKERS`, corretamente distinto
de PASS/GTA diagnóstico. A descoberta de UID foi ajustada para o usuário
Android atual; a enumeração inicial de todos os usuários emitia SecurityException
por perfil 150 restrito, mesmo retornando UID válido. Nova captura sem esse erro.

Build externo:
`C:/Users/usuario/AppData/Local/Temp/quasar-external-refs/mesa263-p71b-src`
e `build-mesa263-p71b`, agora com addon diag1. Outputs ignorados em
`quasar/build-gta-diag1-20261001/`. Mako 1.4.3, PyYAML 6.0.3 e MarkupSafe
3.0.3 instalados apenas em `python-deps` do output; nenhum runtime global
alterado. Verificador diag1 não modifica a lista de produção versionada.
Manifesto do replay em [series-manifest.json](series-manifest.json),
log final em [build-final.log](build-final.log).

## 4. Pacote que efetivamente será testado

`C:/Users/usuario/Downloads/AMD_RADV_Quasar_v0.1.8-diag1.zip`, ID
**Quasar-v0.1.8-diag1**, API 34. Dois arquivos na raiz: meta.json e
vulkan.quasar.so; ELF64 AArch64. Dependências dinâmicas somente Android:
libhardware, liblog, libnativewindow, libsync, libm, libdl, libc.

| Artefato | Bytes | SHA-256 |
| --- | --- | --- |
| ZIP diag1 | 4389720 | `2088ef5482689bd450e8ea81b31885ae5b8bea893c38b9afe23042c675d188e1` |
| SO stripped diag1 | 18266984 | `509b3ee8f391a4ae63bf02627a5e9d19f2f89957a8be9e67b92d5de6b3e95951` |
| SO debug diag1 | 111515216 | `48dd41e04af89e83638c20168081208aae4948b5e60d187d8f99ae8c9c1ad29c` |
| Addon patch | — | `ba15365e294b4d1cf536bfe2ed78cbb2bed6547d03953c2ece6afdab06833a58` |

ZIPs anteriores conferidos e **inalterados**:
0.1.8 de produção SHA `3543999c6ba8f521e4e41cdf4a1940380a966d4fd143161a692b4a2c5b2aa086`;
0.1.7/r2 SHA `9fb9405a3a00e05820987cf1634be95ffde95cec749b244d8ef1e29c7e6e2dac`.
O ZIP foi copiado também para `/sdcard/Download/AMD_RADV_Quasar_v0.1.8-diag1.zip`
sem sobrescrever arquivo existente; SHA no aparelho idêntico ao PC.
Não foi instalado/selecionado automaticamente no app.

## 5. Próxima ação, com critério observável

Importar/selecionar **Quasar-v0.1.8-diag1**, manter opaque/off/DXVK info.
Confirmar READY no novo processo e capturar quando a tela parar, sem fechar
o jogo. Na raiz do repo: `./quasar/scripts/collect-gta-diag.ps1`.
O coletor identifica UID, captura logcat e tenta Wine debug, gera resumo
sem publicar ENV. Outputs privados ignorados; não stagear os logs integrais.

`FAULT_CAPTURED`: olhar primeira falha de cada PID e sequência do ring.
`READY_ONLY`: addon iniciou, mas não capturou erro instrumentado.
`TRACE_INCOMPLETE`: histórico parcial, início/fault possivelmente perdido.
`NO_DIAG_MARKERS`: pacote/processo/log precisa ser identificado; não é PASS.
Depois, corrigir o caminho indicado pela evidência e repetir a mesma carga.
Não desativar features aleatórias nem declarar root cause pelos 10–12 s.

Docs atuais sincronizados. O mirror ChatGPT/quasar é junction para o
workspace Quasar, portanto ambos acessam a mesma documentação/código/Git.
