# Estado vigente — 14/10/2026

Entrega atual: [Quasar v0.2.7 Paridade](../packages/quasar940-adrenotools/quasar4-parity-20261014/README.md).
Fonte: [perfil Paridade](../quasar/radv-integration/magellan-quasar4-parity/README.md),
23 patches e 154 fontes alterados sobre Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.
O pacote foi copiado para Download e conferido pelo hash. Não foi selecionado
ou instalado por esta entrega; o estado selecionado no telefone não foi inferido.

## Capacidades e implementação

| Área | Estado observado / limite |
| --- | --- |
| Identidade | GPU integrada, valor Vulkan 1; classificação não muda o hardware |
| Filas | Uma família, quatro filas, `flags=31`; submissões comuns com readback e protegidas com conclusão passaram |
| Proteção | `protectedMemory=1`, `pipelineProtectedAccess=1`, heap Samsung seguro de 64 MiB e tipos `flags=33`; CPU mmap recusado |
| Extensões | As 13 ausentes na união RADV/stock presentes; features opcionais seguem as combinações efetivamente implementadas |
| BCn | IDs 131–146 exportados; BC1–BC3 nativos, BC4–BC7 por computação; ASTC opt-in; min/max em BC4–BC7 desabilitado |
| Matrizes cooperativas | FP16×FP16 + FP32 → FP32, 16×16×16, ALU de subgrupo 32/64; 256 resultados por caso conferidos na CPU |
| GPA | Sessões de timestamps, clone, reset e reutilização de comandos; contadores, SPM, SQTT e controle de clocks desabilitados |
| Layouts unificados | Cor, D16/D32 e MSAA4/resolve validados; opt-in desliga metadados de compressão nas imagens comuns; vídeo opcional falso |
| Apresentação | AImageReader/BufferQueue com pixels conferidos; IDs, espera, manutenção, compressão e latest-ready passaram; scanout físico não medido |

Os 64 MiB têm função para recursos protegidos e não são RAM adicional ou
evidência de ganho em jogos. O heap comum adicional da versão antiga não
deve ser confundido com este heap protegido.

## Evidência por binário

- Driver entregue `9ee251468de4…`: 33 registros PASS e oito pares BC1–BC3 exatos contra Samsung; dois SKIP de min/max.
- Revisão nativa anterior `a1922a7f8ad2…`: 232 pares exatos / 464 execuções, incluindo filtros, mips, arrays/3D, alpha e três APIs de upload.
- Contadores finais estáveis: GHG=1 e GPF=1 já existiam; os outros quatro contadores ficaram em zero.
- A tentativa de memória protegida por GEM genérico reiniciou o aparelho; foi substituída pelo heap DMA seguro Samsung antes da entrega.
- O descritor experimental BC4 produziu erro e foi abandonado. O resultado externo com endpoints iguais não prova decodificação nativa; silício permanece em investigação.

[Validação final pública](../data/devices/SM-S926B/2026-10-14-parity-final/public/validation.json)
· [BC1–BC3](investigations/bc123-review-20261014.md)
· [Histórico e tentativas](history/quasar4-parity-20261014.md).

## Pendências

Jogos/CTS, desempenho e estabilidade ampla não foram validados por esta
bateria. Defeitos de materiais/sombras do RE2, a assertion Wine de apresentação,
teste físico da política de memória no S24 de 8 GB e regressão de RDR2/Cuphead
continuam separados. Native BC4–BC7 requerem probes não degenerados, código e
logs reproduzíveis; não habilitar descritores experimentais por anúncio.
O [GPUinfo 52457](https://vulkan.gpuinfo.org/displayreport.php?id=52457) é um
snapshot anterior, não o relatório do pacote Paridade.
