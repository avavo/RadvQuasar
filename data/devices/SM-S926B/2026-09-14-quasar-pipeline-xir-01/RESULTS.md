# Quasar — pipeline reutilizável recebe XIR

## Resultado

Foi fechado o primeiro pedaço da próxima integração: `sgpu_pipeline` agora
aceita uma `sgpu_xir` já validada e copia para dentro do objeto imutável tanto
a IR quanto o contrato de recurso. O construtor antigo
`sgpu_pipeline_create(SPIR-V, ...)` permanece intacto e continua sendo o
caminho de regressão legado.

Arquivos ativos:

- `quasar/include/sgpu_pipeline.h`: nova API `sgpu_pipeline_create_xir`;
- `quasar/src/sgpu_pipeline.c`: emissão XIR antes de publicar o objeto,
  cópia do recurso e adaptação explícita de `byte_offset` para o índice da
  API de submit somente na fronteira;
- `quasar/tests/test_pipeline_xir.c`: teste host-only do contrato.

## O que foi confirmado

O teste foi compilado com Zig C para `x86_64-windows-gnu`, com
`-std=c11 -Wall -Wextra -Werror -O2 -g`, e executou:

```text
pipeline_xir=PASS constructor=validated_resource_contract
```

Casos cobertos: XIR SSBO em `set0.binding0`, recurso de 65536 bytes aceito;
recurso de 131072 bytes rejeitado pelo emissor atual; binding `set1` rejeitado.
O construtor não chama DRM/GPU: o teste usa stub de `sgpu_submit_run`, portanto
este artefato é evidência de ownership/validação no host, não de nova execução
no hardware.

Artefatos: `quasar/build-quasar-pipeline-xir-host-20260914-01/` (primeira
compilação do construtor) e `quasar/build-quasar-pipeline-xir-host-20260914-02/`
(teste final incluindo a captura dos campos de submit). O executável final
tem SHA-256
`DD5CCC1C4C489AE0299627BD4E62BD5E82CB75057D044F6CBBE39035BD56BC7A`.

## Limite e próximo bloqueio

`sgpu_pipeline_dispatch` agora prepara a conversão de XIR para o contrato do
submit, mas o cliente NIR ainda chama `sgpu_xir_emit` e `sgpu_submit_run`
diretamente. A próxima mudança isolada é ligar esse cliente à nova API e fazer
um novo build Android; somente então haverá evidência GPU específica do objeto
de pipeline XIR. Não foram adicionados opcodes, layouts ou offsets além dos já
observados.

Nenhuma captura, log, fonte histórica ou build anterior foi sobrescrito.
