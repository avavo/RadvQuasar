# Pipeline restrito com programa próprio — 2026-09-07

## Último estágio e avanço

A sessão anterior deixou SPIR-V/IR/emissor e sgpu_submit_run comprovados.
Faltava um objeto com vida útil explícita para o programa compilado. Agora
sgpu_pipeline_create parseia SPIR-V e mantém uma cópia nativa privada;
sgpu_pipeline_dispatch valida set/binding/range e chama o backend existente;
sgpu_pipeline_destroy libera o objeto CPU. BOs/contexto ainda são por submit.

No SM-S926B, o cliente compilou compact66.spv uma vez e zerou a memória do
SPIR-V antes de usar o objeto. Rejeitou binding1 com -ENOTSUP (-95), antes
de abrir a GPU, e executou três chamadas no mesmo pipeline:

| Chamada | Entrada | Readback | Fence / efeito |
| --- | --- | --- | --- |
| 0 | 13579BDF | 13579C21 | concluída, uma palavra, guardas intactas |
| 1 | 2468ACE0 | 2468AD22 | concluída, uma palavra, guardas intactas |
| 2 sem dispatch | 13579BDF | CAFEDEAD | concluída, zero mudanças |

CS_SUBMIT e WAIT_CS raw0/errno0; seqno1; contexto1/lista1, handles1/2/3/4.
Cada contexto antes/depois: hangs/reset/state2_flags/fault_count zero.
IB VA0x08000000 RWX, 1024 bytes, alinhamento32/32, COMPUTE IP1 instance0
ring1; BOs64KiB alinhamento4096; saída0x300080000 RW, programa0x100240000
RWX, descritor0x100050000 RW, metadata0x100050140 com origem zerada.
Um chunk IB id1 length_dw8, flags0; syncobj nenhum, fence seqno/WAIT_CS,
timeout monotônico absoluto2s e limite externo15s. Todos fecharam fd.
pipeline.log contém o IB inteiro, chunks, BO list e retornos/errno.

## Evidência e reprodução

Build NDK/API34: radv-xclipse940/build-pipeline-20260907-01, compilação
-Wall/-Wextra/-Werror e análise estática sem diagnósticos.
SHA256 binário: 13895F92992188FFEEF7564F35C52BEFEC330A3E8A76A2176D3442355A9B9DA6.
SHA256 SPIR-V: 19998A27C1787A88C888C74D2088B3B9ED8CCF15817A506A14C7E2C97654DF72.
identity.log confirma firmware S926BXXSHDZH3 e hashes remotos. Cada JSON
adjacente preserva comando exato, horário, exit code e hash do log.
Dmesg antes/depois negado (exit1); logcat kernel vazio (exit0).

Build: scripts/build-submit-client.ps1 -Pipeline -OutputDirectory <novo>.
Cliente: timeout 15 sgpu-pipeline-client compact66.spv.
O cliente possui expectativas CPU para add66; não é executor de SPIR-V geral.
Meson recebeu opção sgpu_cp_dir para soc15d.h, ausente no include UAPI;
seus targets foram ajustados, mas esse caminho Meson não foi executado.

## Limites e retomada exata

Confirmado: propriedade do programa pelo pipeline e reuso após sobrescrever
a entrada; rejeição de binding incompatível antes da GPU. Nenhum novo valor
de ABI/ISA foi inferido neste experimento. Não há pipeline Vulkan/RADV aqui.
O range aceito é somente64KiB e a saída permanece alocada pelo backend.
Os valores >=65 aceitos pelo emissor anterior são generalização experimental:
capturas/execução comprovam65,66 e0x12345678, não todo o intervalo uint32.

Próximo bloqueio técnico: dar vida útil explícita ao BO de saída e binding,
para que chamadas reutilizem recursos GPU, preservando ownership e teardown
após fence. Começar pelo mesmo layout já comprovado. Range/offset variáveis
exigem captura controlada antes de ampliar o contrato. ISA geral, cold boot,
NIR/ACO, rendering e WSI continuam pendentes.
