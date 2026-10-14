# Quatro extensões VK_QUASAR: validação no Xclipse 940

Data: 2026-10-12. **PASS para o escopo abaixo**, usando ICD direto em uma
sonda isolada em `/data/local/tmp`, sem mudar o driver selecionado nos jogos.
[Identidade do binário e escopo](public/validation.json),
[pacote experimental](../../../../packages/quasar940-adrenotools/quasar4-experimental/README.md).
Hashes locais e remotos do driver e probe coincidiram.

| Modo | Evidência | Resultado |
| --- | --- | --- |
| Opt-in desativado | absent.log (`absent.log`, arquivo privado local) | 0 das quatro extensões, features desativadas |
| API | api.log (`api.log`, arquivo privado local) | 4 extensões, features, sessão, IDs, ownership, queue/submit, frames, conselho e telemetria; feature ausente rejeitada |
| GPU | gpu.log (`gpu.log`, arquivo privado local) | `vkCmdFillBuffer`, readback host e guardas, `wrong=0`, `guard_violations=0` |

Os três processos terminaram com código zero. Cada par `.before.json` e
`.after.json` de `/sys/kernel/gpu/gpu_info` é idêntico. O runner tem timeout
por processo e recusa execução se detectar jogos/emuladores conhecidos ativos.

No backend, target e relatório CPU foram encaminhados no modo API. No modo
GPU, target e relatório com CPU/GPU reais foram encaminhados, com
`status=1` (FORWARDED), `reasons=0x200` (PARTIAL_BACKEND),
`report_mask=0x7`. O timestamp GPU medido no primeiro fill foi 11.796 ns;
é uma sonda de transferência muito pequena, sem relevância como benchmark de jogo.
O status térmico Android estava disponível. Frequência, potência, utilização
e temperatura GPU não foram apresentadas como medidas válidas.

O teste host de política passou: limites, IDs, aposentadoria/cancelamento,
expiração observada, sobreposição CPU/GPU, feedback antigo e máscaras de validade.
Build Android arm64/NDK r29/API 34 passou; o
[replay](../../../../quasar/radv-integration/magellan-quasar-hints/profile.json)
reproduziu 134 arquivos com cobertura dos inputs rastreados.

Um candidato inicial apresentou crash no teardown após a primeira chamada
ADPF, associado a destrutor TLS Android/Binder com biblioteca descarregada.
A versão deste pacote conserva o mapeamento de `libandroid` com
`RTLD_NODELETE` e libera o backend após o join do worker. Os três modos foram
reexecutados e passaram com o binário final; os logs publicados são dessa execução.

Esta evidência não cobre FPS de jogos, regressões prolongadas, bateria,
precisão de sensores, scheduler, apresentação, Eden, Wrapper ou CTS.
