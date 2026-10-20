# Continuação da revisão do port — r9, 19/10/2026

A leitura do contexto além das ocorrências da [r8](port-policy-residuals-r8-20261019.md)
identificou outra adaptação que conservava o bloco original com nomes trocados:
o remapeamento PM4 do preâmbulo. Ela foi reescrita. A rodada também reúne onze
decisões de geometria e a restrição DCC/MSAA no contrato Quasar e remove dois
macros antigos sem uso. Não altera os requisitos dos registradores ou formatos.

## Implementação

O preâmbulo descreve as duas janelas remapeáveis, contexto e shader, em uma
tabela de opcode/base. A política Quasar encontra a janela, converte o offset
de bytes para dwords, usa o tradutor já local e retorna bytes. Opções desativadas
e outros espaços mantêm o offset. A integração preserva a avaliação condicional
da opção de remapeamento, o endereço original da operação privilegiada e a
seleção posterior de pacotes normais/pares.

`quasar_gpu_uses_modern_geometry` resolve a geração do motor de geometria uma
vez por decisão. Onze guardas positivos/negativos passam a consumir essa
política: seleção NGG, argumentos de shaders, queries, ring e streamout.
O helper de streamout da r8 utiliza a mesma decisão. Os bits das estruturas
e das chaves de cache continuam no mesmo lugar.

`quasar_gpu_dcc_msaa_supported` reúne o contrato de amostras/FMASK/geração.
MSAA em hardware anterior à geração que dispensa FMASK continua exigindo FMASK
para DCC. A exclusão necessária à 940 permanece. Os macros `AC_MGFX_GEN` e
`AC_MGFX_MOD`, sem consumidores, foram removidos; isso é retirada de código
morto, não substituição de dois algoritmos.

## Validação host

O [teste da rodada](../../quasar/scripts/test-port-contract-r9.py) recupera o
commit r8 `84ae6b1b8b865adcf985da09095d98f52ba4d98f` pelo Git e extrai funções
reais. A execução final compara:

- **1.049.040 pares PM4**: setter completo, chamadas e argumentos do tradutor,
  consulta da opção, seleção de pacotes e caminho privilegiado. Inclui espaços
  de registradores, limites, offsets desalinhados, opções e valores de dados.
- **3.932.160 pares NGG**: função completa de seleção de estágios, presença de
  VS/TES/GS/mesh, próximos estágios, XFB, limites de geometria, flags e escolha
  de subgroup 32/64. Estados sem shaders também são comparados.
- **400 pares DCC/MSAA**: a condição real anterior e atual, com gerações,
  amostras normais/limites e FMASK ligado/desligado.

São **4.981.600 pares**, com resultados iguais. Os enums de hardware/shader,
constantes de registradores e mapa Quasar vêm dos arquivos reais; as interfaces
externas são simuladas. Isso não valida execução física dos pacotes na GPU.
Os controles da r8 foram repetidos com os headers atuais: outros 33.600 pares
de IDs de compute e streamout coincidem.

A fixture inicial teve uma correção de tipo para `MESA_SHADER_NONE=-1` e usou
indevidamente o limite de estágios GL, que não inclui mesh. A execução final
usa `MESA_SHADER_MESH_STAGES`, com assert estático, e compara os campos de
estado explicitamente. As tentativas anteriores ficam identificadas no
[histórico da fixture](../../reports/audits/quasar-port-policy-r9-20261019/fixture-history.json)
e não contam como validação aprovada.

## Auditoria e limites

A busca entre arquivos usa o mesmo comparador da r8, sem mudar limiares:
215 arquivos candidatos, 117 arquivos de referência, de 12 para 10 janelas
agrupadas. A revisão adicional de linhas menores passa de 45 para 42 linhas.
As duas definições removidas e a expressão DCC/MSAA explicam essa redução.
O bloco PM4 com símbolos renomeados foi identificado por leitura manual;
contadores textuais não substituem essa leitura.

As dez janelas e as 42 linhas restantes têm decisão publicada. Incluem nomes,
assinaturas e chamadas de APIs, código comum de integração, campos de hardware,
endereços AMD, constantes EAC e atributos GLSL de workgroup. Trechos executáveis
curtos que integram interfaces também são conservados. A revisão não os
apresenta como autoria exclusiva Quasar. Não se alteram protocolos ou
constantes somente para forçar zero coincidências.

O comparador contextual original continua em zero no escopo definido. Nenhum
desses resultados certifica ausência absoluta de código derivado, independência
de origem, clean room ou percentual de autoria. A reimplementação preserva
comportamento conhecido; referências, créditos e histórico permanecem.
O packer ASTC de Lee Gao e as tabelas Mesa/Intel continuam com suas origens.

## Fonte e aparelho

O [perfil r9](../../quasar/radv-integration/vendored-mesa-port-contract-r9-20261019/source.json)
fixa 13.038 entradas: dez arquivos modificados e um novo teste em relação à r8.
Defaults BCn, opção ASTC8, índices de programas e chaves de cache não mudam.
Os ZIPs entregues anteriormente conservam suas identidades.

A build Android nova passou em 877 etapas, com as 13.038 entradas verificadas
após compilar. Biblioteca stripped: 18.246.520 bytes,
SHA-256 `87bde1d083340ccba60cf6bb7f3a4efe855e43bc7e605d0e9017677637721e62`.
As quatro exportações públicas coincidem com as da r8.

O ADB continuou sem aparelhos. A documentação e publicação prosseguem conforme
solicitado; validação desta biblioteca no celular fica pendente. Não se
reaproveitam testes GPU de outro hash para apresentá-la como testada. Não há
afirmação de ganho de FPS, memória, qualidade BCn ou CTS completo nesta rodada.
[Build e evidência](../../reports/audits/quasar-port-policy-r9-20261019/README.md).

```powershell
python quasar/scripts/mesa-source.py --profile quasar/radv-integration/vendored-mesa-port-contract-r9-20261019/source.json
python quasar/scripts/test-port-contract-r9.py --baseline-ref 84ae6b1b8b865adcf985da09095d98f52ba4d98f --zig <zig.exe> --mesa-build <build-Mesa> --output <saida-nova>
python quasar/scripts/audit-port-short-lines.py --profile quasar/radv-integration/vendored-mesa-port-contract-r9-20261019/source.json --archive <arquivo-Mesa-pinada> --reference <checkout-e4b202e> --output <resultado.json>
```
