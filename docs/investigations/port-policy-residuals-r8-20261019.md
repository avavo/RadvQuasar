# Revisão ampliada do legado do port — r8, 19/10/2026

A revisão encontrou duas integrações que ainda conservavam a implementação
ou a estrutura da referência Jim, embora o comparador da r7 já retornasse zero.
Elas foram reescritas no contrato Quasar. **Zero no comparador anterior não
significava zero código derivado**, e esta rodada também não certifica origem
independente, autoria exclusiva ou ausência de qualquer fragmento curto.

## Mudanças

- O layout dos IDs locais de compute deixa de repetir a expressão da referência.
  A integração resolve primeiro a ISA pelo contrato Quasar; a política de IDs
  distingue ISA com IDs empacotados, GPU gráfica legada e acelerador compute.
- A opção `disable_streamout` deixa de repetir a condição da referência com um
  campo renomeado. Ela consome a capacidade de streamout da política Quasar,
  considerando a geração e a presença do motor de geometria.

Não há alteração intencional dos resultados dessas decisões, dos formatos BCn,
dos defaults ou das chaves de cache. A opção BC7 ASTC 8×8 continua desligada por
padrão. A reimplementação conhece o comportamento anterior; não é clean room.
Créditos, avisos e histórico permanecem.

## Como a busca foi ampliada

A referência permanece fixada em `e4b202ed06e1cf0170d436e01b0ff633036de7d6`,
com o mesmo arquivo oficial da base Mesa `3c51dc0c`. O comparador contextual
original continua em zero antes e depois.

O novo [comparador entre arquivos](../../quasar/scripts/audit-port-cross-file.py)
examina **215 arquivos candidatos e 117 arquivos da referência**, incluindo
todos os arquivos C/C++/GLSL pinados em `quasar/include`, `quasar/src` e
`quasar/shaders`. Compara janelas exatas de 40 tokens, ignora comentários e
espaços, preserva identificadores e strings, exige 12 tokens em linhas
modificadas da referência e exclui janelas encontradas nos arquivos upstream
do escopo. Ele consegue localizar texto que mudou de arquivo.

As 14 janelas agrupadas anteriores passam a 12. Isso **não é uma contagem de
implementações do Jim**. As 12 ocorrências restantes incluem chamadas Mesa,
nomes e valores de registradores AMD, interfaces Vulkan, contexto em torno
de políticas já reimplementadas e a tabela normativa EAC. Todas têm decisão
no [registro de revisão](../../reports/audits/quasar-port-policy-r8-20261019/review.json).
Não se alteram constantes de formato ou protocolos para reduzir esse número.
A condição de streamout foi identificada por leitura manual: seu campo já
havia sido renomeado e o detector não a identificava integralmente.

Trechos menores, mudanças de nomes e reestruturações podem escapar ao teste.
As decisões manuais cobrem os achados desta revisão; não constituem prova
matemática sobre a origem de todo o driver.

## ASTC e outras origens

O `bc_astc_pack.h` utilizado no BC5 e no BC7 ASTC8 tem origem em **Lee Gao /
bcn_layer**, documentada desde o [porte de 5/10](../references/bcn-astc-transcode.md).
Ele não foi identificado como código do Jim. As tabelas BPTC conservam origem
Mesa/Intel; a tabela EAC contém constantes de formato. Essas dependências e
seus avisos continuam presentes. Os antigos decoder, controlador BC, LUT EAC
e cabeçalho cpushare do Jim continuam ausentes dos inputs de produção.

## Validação e reprodução

O [teste host](../../quasar/scripts/test-port-residuals.py) extrai as atribuições
reais do commit anterior `08dc13b5b6d5297329bf6914bd59462a82a2dcfb` e do candidato.
Compara 16.800 decisões de IDs locais e 16.800 opções de streamout, percorrendo
os enums AMD reais, valores de fronteira e combinações de gráficos, ISA
híbrida e geometria. Todos os **33.600 pares** coincidem. As estruturas externas
são simuladas; este teste não submete trabalho à GPU.

O [perfil de fonte](../../quasar/radv-integration/vendored-mesa-port-residuals-20261019/source.json)
fixa 13.037 entradas: três arquivos de produção modificados e o novo teste.
O perfil ASTC8 anterior e o ZIP já entregue mantêm suas identidades.

A compilação Android nova passou em 877 etapas. A biblioteca stripped tem
18.246.632 bytes e SHA-256
`861083950a5e1e6f5153f698150e218b53bcd1df92178c62fe6a9688ca7c71b4`;
as quatro exportações públicas coincidem com as da ASTC8 anterior. As 13.037
entradas foram verificadas novamente após a compilação.

```powershell
python quasar/scripts/mesa-source.py --profile quasar/radv-integration/vendored-mesa-port-residuals-20261019/source.json
python quasar/scripts/test-port-residuals.py --baseline-ref 08dc13b5b6d5297329bf6914bd59462a82a2dcfb --zig <zig.exe> --output <saida-nova>
python quasar/scripts/audit-port-cross-file.py --profile quasar/radv-integration/vendored-mesa-port-residuals-20261019/source.json --archive <arquivo-Mesa-pinada> --reference <checkout-e4b202e> --output <resultado.json>
```

O ADB não apresentou aparelhos nesta rodada. Conforme a preferência do usuário,
o trabalho seguiu para documentação e publicação. A validação no aparelho da
nova biblioteca fica pendente; os resultados GPU da ASTC8 anterior pertencem
ao hash anterior e não são reapresentados como testes deste binário.
Não se afirma ganho de FPS, redução de memória, melhoria de qualidade BCn ou
CTS completo nesta mudança. [Build e evidência](../../reports/audits/quasar-port-policy-r8-20261019/README.md).
