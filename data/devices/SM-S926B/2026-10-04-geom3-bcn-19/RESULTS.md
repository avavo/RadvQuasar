# geom3 — entrega experimental da camada BCn

2026-10-04, SM-S926B, sem root. Pedido do usuário: preservar o trabalho extra
BC4–BC7 da revisão e criar `AMD_RADV_Quasar_v0.2.5_geom3.zip`.

**Pacote criado; validação completa da camada OPEN.** O ICD é exatamente o
geom2 já existente. A novidade é a camada externa `leegao/bcn_layer`
`20a34110a47db879aba7a5aa6d08604259f8287a` + 0001 + 0002 experimental.
Não é um novo patch Mesa nem um fix comprovado do RDR2.

## Composição e entrega

`meta.json` + `vulkan.quasar.so` continuam na raiz adrenotools; a biblioteca,
manifest e licenças da camada estão em `bcn/`. O
[manifest de integridade](package-integrity.json) verifica as oito entradas
e os bytes das duas bibliotecas dentro do ZIP. **Não é teste GPU.**

Biblioteca da camada: replay final `bcn_layer-hardening-replay-20261004-03`,
build `quasar/build-bcn-hardening-replay-20261004-03`. ELF64 AArch64, dependências
`libm.so`, `libdl.so`, `libc.so`; libc++ estático. ICD geom2:
`quasar/build-geometry-0025-closure-20261004-01/package/vulkan.quasar.so`.

A cópia privada para testes/ativação foi criada em
`/data/user/0/com.ludashi.benchmark/files/quasar-geom3-bcn/layer`, sem substituir
`files/imagefs/usr/lib/libbcn_layer.so`. A seleção do ZIP **não ativa essa
camada automaticamente**; [guia e limites](../../../../packages/quasar940-adrenotools/geom3/README.md).
Nenhuma configuração global do launcher foi alterada.

ZIP disponível em Downloads no PC. **Transferência para Download do telefone
pendente:** o ADB desconectou durante a matriz e depois não listou aparelhos.
A solicitação de reconexão foi enviada ao usuário; não atribuir esse evento a
um hang/fault sem evidência. As capturas completas permanecem no diretório
privado do telefone, pendentes de pull.

## Testes da revisão final, sem transferir provas anteriores

| Caso | Resultado / limite |
| --- | --- |
| Android CPU staging | **PASS 7/7**, requirements size/type bits, fallback, limpeza em falha, zero size; `gpu_tested=0`. Observado na saída da ferramenta, sem log integral salvo no PC |
| Estado compute — fixture revisado | **PROVEN no fixture**, legacy/core/KHR, 420 dispatches por API: **1260/1260**, `wrong=0`, `guard_violations=0` |
| Matriz 14 formatos × 4 variantes × 3 APIs | **INCOMPLETE**, 36 casos nativos BC1/2/3 UNORM concluídos; desconexão antes de confirmar BC4–BC7 |
| Samsung pareado da revisão final | **NOT TESTED**; não declarar PASS dos 36 nativos só por guards intactos |
| BC4–BC7 nesta revisão final | **NOT PROVEN**; provas de builds anteriores continuam separadas |
| Jogos / FPS / regressão 220/220 com esta camada | **NOT TESTED** |

[state-runner.log](state-runner.log) registra a biblioteca realmente carregada
e os três resultados completos. O probe usado é
`quasar/build-bcn-pattern-native-20261004-02`,
[manifest original do build](probe-build-manifest.json). O fixture corrigido
inclui barreiras entre writes, limpeza/mudança dos valores entre resets,
wait finito e destruição explícita dos objetos; substitui a limitação do
fixture antigo, **não prova todos os estados possíveis**.

[quasar-runner.log](quasar-runner.log) preserva a matriz parcial. Seus casos
nativos reportam FAIL contra o oracle CPU simplificado, `max_delta=2` e guards
intactos. Isso é **observação, não PASS**: na
[rodada anterior com camada original](../2026-10-04-bcn-native-closure-18/RESULTS.md)
o PASS nativo veio de 120 pares Samsung byte a byte. Esse controle e o controle
anterior de 72 pares não substituem o controle final desta biblioteca.

O runner compara `gpu_info` inteiro antes/depois e para se mudar. Os 1260
dispatches de estado completaram sem esse STOP; último contador observado
antes da desconexão: GHG=1, GPF=1, GTO=0, GCF=0, GRH=0, GRF=0. Não há snapshot
final recuperado da matriz parcial. Os dois valores 1 vêm do incidente BC4
anterior, não declarar investigação historicamente sem faults.

## Riscos e continuidade

O [0002](../../../../packages/bcn-layer/EXPERIMENTAL.md) permanece experimental:
fail-closed em transfer-src/readback comprimido e usos não implementados.
**Pode rejeitar jogos que pedem transfer-src para texturas**, mesmo quando só
as amostram. Isso não deve ser contornado anunciando suporte fictício.
Descriptor buffer, shader objects, arrays/3D, secondary CB, concorrência,
filtering e custo do histórico de binds/pushes não estão certificados.

Vulkan 1.4 e 0025 são herdados do ICD geom2; 227 extensões continuam OPEN
(223/209 na medição anterior). O RDR2 continua FAIL relatado/causa OPEN.
Não foi reexecutada a regressão 220/220 com a camada experimental.

Próxima validação: reconectar, puxar capturas intactas, executar matriz final
em novo diretório (preservar a parcial) e controle Samsung pareado; só então
testar jogos com ativação confirmada. Não promover o candidato globalmente.

Metadados, helper de empacotamento, instruções e evidência são versionados;
ZIP/SO ficam ignorados. Workspace e mirror são o mesmo checkout via junction.

[69 testes host](host-tests.log) passaram, incluindo seis testes novos de
metadados e segurança do packager. O packager final verificou o ZIP completo;
nenhum desses resultados certifica a emulação BC4–BC7 ou um jogo.
[Auditoria de navegação](repository-audit.json): zero links locais quebrados,
sem alterar/apagar os relatórios históricos.
