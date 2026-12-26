# Revisão dos resíduos do porte JimVulkan — 14/10/2026

A revisão anterior agrupou código executável de compatibilidade com ABI/dados de hardware. Essa classificação era ampla demais. **Ainda não é correto apresentar esta build como “100% sem JimVulkan”.** A contagem textual não estabelece autoria exclusiva e a remoção de avisos explícitos não prova ausência de lógica herdada.

Foram revisados novamente todos os 66 arquivos do escopo. O novo perfil é `quasar4-own-residual`, versão local v0.3.1, sobre a mesma base Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`. O código atual do Jim continua fixado em `e4b202ed06e1cf0170d436e01b0ff633036de7d6`, com conteúdo/hashes registrados na [referência anterior](../jimvulkan-replacement-20261014/public/current-jim-references.json); a origem do delta continua sendo o import `b14b8774b8b139a6f11f0948e499ab8cef663d14` comparado ao Mesa 26.2.1.

## Substituições desta revisão

O patch `0034-owned-residual-gpu-memory-format-policy.patch` altera nove fontes Mesa e usa três headers próprios, com oito grupos de política:

1. Resolução conjunta da geração do núcleo e dos descritores, e override validado de CLEAR_STATE.
2. Decisão de término de bloco NSA no ACO: tabela explícita distingue manter estado, consumir separador existente e inserir padding.
3. Política GLC/DLC para acessos legados, com flags de hardware fornecidas pelo chamador.
4. Construção dos campos MSAA do color buffer, preservando os bits superiores e separando MGFX2 do layout híbrido genérico.
5. Regra de CMASK para MSAA.
6. Adaptação do descritor FMASK, nas **duas** posições de construção/atualização. A contagem anterior mostrava apenas uma delas.
7. Finalização dos tipos UMA: verifica capacidade antes de alterar, preserva outros heaps e evita duplicar um tipo GPU-only já existente.
8. Seleção de carrier BC/ASTC e formatos nativos, com filtragem explícita das capacidades realmente disponíveis.

Também foi retirado um dump de layout remanescente. Os blocos anteriores foram retirados dos consumidores; eles agora chamam as políticas em `quasar_gpu_policy.h`, `quasar_memory_layout.h` e `quasar_bc_format.h`. Essa reimplementação foi informada pela referência solicitada pelo usuário; não constitui declaração de clean room nem de originalidade exclusiva das regras do hardware.

## O que continua coincidindo

O detector passou de **271 linhas em 40 arquivos para 206 em 38 arquivos**. Todas estão em [residual-lines.md](residual-lines.md), com contexto e evidência em [residual-lines.json](public/residual-lines.json).

| Categoria conservadora | Linhas |
|---|---:|
| Contexto upstream verificado por igualdade | 7 |
| Diretivas de build/preprocessador | 55 |
| Declarações de interface | 20 |
| Código executável de compatibilidade preservado | 117 |
| Tokens comuns de controle (`break`, `else`, `return`) | 6 |
| Nome do alvo do hardware | 1 |

As 117 linhas executáveis incluem emissões PM4, adaptações de domínio VRAM/GTT/importação, seleção de layout/capacidades, guardas de metadados e integração com módulos próprios. **Não são chamadas de “apenas ABI/dados”, nem são todas atribuídas como autoria exclusiva do Jim.** Continuam explícitas; portanto, a revisão não certifica zero código herdado. A classificação é intencionalmente conservadora: linhas isoladas podem ser parte de um bloco já reimplementado ou de chamadas padrão. Os [66 arquivos e decisões](files-66.md) permitem revisar isso sem esconder os adaptadores.

O valor de compatibilidade FMASK equivalente a `0x402` foi preservado. A revisão verifica a preservação de comportamento e os campos numéricos, mas não apresenta esse valor como uma descoberta independente sobre o silício. Remover chamadas ou trocar nomes apenas para baixar a contagem não provaria autoria.

## Validação

A [verificação final](public/validation.json) confere 36 patches, 156 entradas de fonte, 65 inputs externos e igualdade byte a byte entre a biblioteca reconstruída e a testada. O campo de validação do perfil foi atualizado depois dos testes; [profile-tested.json](public/profile-tested.json) preserva o manifesto anterior, e o verificador confirma que só os metadados de validação mudaram.

A biblioteca passou no SM-S926B em 20 cenários raster, 26 BC e 15 controles nativos: filas, matrizes 32/64, GPA, layouts, release/fences Android, alias de heap com alocação/readback e seis modos BufferQueue. Quatro pares ASTC foram idênticos à referência anterior sob os mesmos controles com perdas. Os contadores de falha da GPU permaneceram estáveis.

Na bateria adicional de MSAA, **nove cenários tiveram imagens resolvidas e amostras individuais idênticas à v0.3.0**: 18 pares de buffers. Dois cenários 8× não eram suportados nas duas builds e ficaram SKIP. Foram exercitados depth, sample shading, máscara/alpha-to-coverage, resolve por comando, FP16 e RGB sem alpha. O primeiro ensaio RGB sem alpha revelou falta de `src.frag.spv` no conjunto da sonda; o shader foi acrescentado e os casos afetados foram executados novamente, mantendo o registro anterior como falha de infraestrutura.

Os testes CPU novos cobrem 256 configurações válidas/inválidas, 20.480 combinações de atributos MSAA, 13.824 bits de capacidades, oito estados NSA e as guardas dos descritores. A memória cobre 496 limites do alias e 32 limites de criação/localização de tipos, sem mutação parcial e com idempotência. Oito registros host com hashes de inputs atuais foram verificados. [Evidência nativa e hashes](public/device-validation.json).

Não foram executados jogos, CTS, scanout físico ou benchmarks de desempenho. Comparar MSAA com a build anterior comprova preservação desses resultados, não conformidade completa. A bateria no Xclipse 940 não certifica o workaround NSA para todas as gerações de ISA. As limitações NV de broadcast múltiplo/zero-mask e fallback mesh anteriores permanecem. O driver selecionado no launcher não foi alterado.
