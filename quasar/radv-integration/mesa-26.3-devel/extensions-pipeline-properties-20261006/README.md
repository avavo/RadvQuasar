# 0041 — propriedades de pipelines no Xclipse 940

Candidato sobre perf-restored + 0040. Implementa a extensão, seu feature bit
e `vkGetPipelinePropertiesEXT`, em vez de só anunciar um booleano.
[Contrato Khronos](https://docs.vulkan.org/refpages/latest/refpages/source/VK_EXT_pipeline_properties.html).

Arquivos alterados: `radv_physical_device.c`, `radv_pipeline.c` e
`radv_pipeline.h`. Extensão/feature limitados ao 940. Na inicialização comum
do pipeline, somente se o aplicativo habilitar `pipelinePropertiesIdentifier`,
gera um identificador de 16 bytes usando BLAKE3, UUID do cache, serial atômico,
timestamp e endereço do objeto. A consulta copia esse valor imutável.
Sem alocação na consulta; requests sem feature/tipo suportado retornam erro.

O identificador pertence ao **objeto e à sua vida útil**: não é chave de cache,
hash canônico do estado, assinatura de shader, handle GPU nem promessa de
igualdade entre processos/recriações. Serve para associar metadata e registros
de ferramentas ao pipeline vivo. A especificação deixa sua definição a cargo
da implementação. [API](https://docs.vulkan.org/refpages/latest/refpages/source/vkGetPipelinePropertiesEXT.html).

Não altera hash/chave do cache de shaders, ACO/NIR, PM4, ABI de descriptors,
BCn/ASTC, estado gráfico ou sincronização. Sem feature habilitado, não gera
identificadores; o struct interno de pipeline ganha 16 bytes.

**PROVEN CPU/API no S926B, direto e Wrapper:** 32 pipelines (8 compute,
8 graphics, 8 GPL vertex-input, 8 ray tracing), IDs não nulos/distintos,
4.096 consultas concorrentes estáveis e guards intactos. Controle negativo
perf-restored rejeita a extensão. Repetição com `RADV_DEBUG=nocache` PASS.
Nenhum pipeline foi desenhado/dispatched/traced: **GPU/jogos NOT TESTED**.
Isso não valida execução de ray tracing, GPL completo ou estabilidade geral.

Replay `--profile extensions2`: **38 patches/113 arquivos PASS**.
Build Android **91/91 PASS**. Base ativa perf-restored e seus artifacts intactos.
[Evidência](../../../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/RESULTS.md) ·
[Pacote candidato](../../../../packages/quasar940-adrenotools/extensions2/README.md).

O candidato seguinte é [extensions3](../../../../packages/quasar940-adrenotools/extensions3/README.md),
com 0042 adicional. Provas API acima pertencem ao extensions2; reexecução
CPU/API na build final pendente após a queda ADB. Não alterar o snapshot anterior.
