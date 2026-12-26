# Auditoria e substituições — 14/10/2026

**Revisão posterior:** a [segunda auditoria dos resíduos](../jimvulkan-residual-review-20261014/README.md) corrige a classificação ampla de hardware/compatibilidade usada aqui. Nem todo trecho preservado é apenas ABI/dado. Este relatório e o pacote v0.3.0 representam o estado anterior.

Os 66 arquivos identificados foram revisados individualmente: **41 receberam substituição de implementação, seis módulos antigos foram removidos e substituídos, e 19 foram preservados com justificativa** (um upstream Mesa, seis de hardware e 12 de interface/compatibilidade). A decisão e a referência GitHub de cada arquivo estão em [files-66.md](files-66.md) e [progress.json](public/progress.json).

Isso não significa 66 arquivos inteiros reescritos ou código 100% exclusivo do Quasar. A comparação conservadora passou de **2.662 linhas coincidentes em 66 arquivos para 271 em 40 arquivos**. Os seis arquivos ativos com aviso explícito Jim foram removidos/substituídos; os créditos do código Mesa, Intel e Lee Gao efetivamente utilizado foram preservados. Permanecem deliberadamente declarações ABI, constantes/layouts do hardware, adaptações curtas e workarounds, inclusive o NSA_MIMG/s_nop listado na revisão. Essas coincidências não são atribuídas como autoria exclusiva nossa. Patches históricos e suas atribuições continuam arquivados.

O import usado para rastrear o delta é `b14b8774b8b139a6f11f0948e499ab8cef663d14`. Todos os 66 correspondentes também foram consultados no [Jim atual fixado em e4b202e](https://github.com/JimVulkan/radv-xclipse/tree/e4b202ed06e1cf0170d436e01b0ff633036de7d6), com conteúdo e hashes em [current-jim-references.json](public/current-jim-references.json). Os números medem coincidência textual em contexto, não autoria exclusiva, porcentagem de copyright ou certificação de clean room. Código movido ou reescrito pode escapar desse detector.

## Implementações substituídas

- NIR de passthrough, máscara e swizzle: novo módulo, saída temporária e commit por emissão/fim do estágio; estado de viewport compacto próprio.
- Layout Android/Samsung: parser e inferência de stride com limites, tamanho da alocação e planos validados.
- Mapeamento de registradores: dados derivados dos headers Samsung, 352 registros em 162 intervalos e busca própria.
- Opções, cache e ISA: parsing validado, cache concorrente dinâmico, hash canônico sem limite de 256 opções e permissões ISA centralizadas.
- Memória: pool por winsys com orçamento e fechamento concorrente; alias de heap copia tipos reais com verificação de capacidade.
- Sincronização: fallback controlado de disponibilidade/exportação e spans de relógio próprios.
- BC4–BC7: decoder C++/GLSL próprio, sete destinos tipados e nova integração meta, sem histograma global. BC6H usa escrita de bits half por pixel; o caminho anterior por bloco falhou nos testes HDR e não foi entregue.

## Validação da biblioteca entregue

[validation.json](public/validation.json) verifica 156 entradas de fonte, 35 patches, 64 inputs externos, símbolos antigos ausentes e identidade entre a biblioteca reconstruída e a testada. O perfil `quasar4-own-closure` mantém a base Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`. O build ID RADV foi alterado e a ABI de cache é `quasar-owned-bc-abi-v4`.

No SM-S926B, o mesmo SHA-256 passou em **20 cenários raster, 26 cenários BC e 15 controles nativos** (42 processos/registros). Os controles incluem quatro filas, matrizes 32/64, GPA, sete layouts de imagem, 16 ciclos de release/fence Android, heap adicional com alocação/readback e seis modos de apresentação BufferQueue. Quatro pares ASTC foram idênticos à build own-diag com os mesmos controles. Contadores de falha da GPU não mudaram. [Registro e hashes da evidência](public/device-validation.json).

BC6H unsigned/signed em saída float preservou valores maiores que 1 e negativos com diferença zero; BC7 UNORM foi exato. Os demais caminhos respeitaram as tolerâncias registradas de até 1 LSB, ou 2 LSB para BC1–BC3 nativos. ASTC continua sendo um caminho com perdas, comparado à versão anterior, não ao oracle sem compressão.

Testes CPU das implementações reais: 4.242 cenários NIR com validador, 300.000 blocos BPTC e 131.072 pares RGTC, 160.000 ciclos concorrentes do pool, 13.398 casos Android, 8.000 consultas concorrentes de opções, 768 registros no hash de cache, 496 limites de heap e 36 cenários de sincronização. Registros históricos de 196.612 comparações de mapa, 65.536 roundtrips de viewport e 1.024 políticas ISA também estão preservados. Os sete shaders atuais passaram no validador SPIR-V.

Uma primeira sonda de filas do heap adicional recusou o número de heaps antes de alocar: ela exigia a topologia padrão. O modo corrigido `alias-queues` valida a topologia adicional e força alocação nos novos tipos, com readback nas quatro filas. O resultado anterior foi preservado, e os testes finais estão no diretório `2026-10-14-own-closure-v2`.

## Limites

Não foram executados jogos, CTS ou benchmarks de desempenho. Os testes BufferQueue não certificam scanout físico nem concorrência com o compositor real. As limitações anteriores de broadcast múltiplo/zero da máscara de viewport e fallback mesh continuam declaradas; não se afirma conformidade completa das extensões NV. A build instalada/selecionada do launcher não foi trocada.
