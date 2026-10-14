# Validação final da paridade Vulkan

[Resultado agregado](public/validation.json): PASS para o driver
`9ee251468de4fceda84a086a39ef7c2ec4afda0f8d57bce310132bcc3e7d44c5`.
33 registros de execução passaram, além de oito pares nativos BC1–BC3 com
readbacks idênticos ao Samsung. Os contadores completos foram estáveis.
Os valores históricos GHG=1/GPF=1 já existiam antes desta bateria.

`native-audit.log` verifica as 13 extensões solicitadas, os 16 formatos BCn,
GPU integrada, família única de quatro filas e features de proteção.
As sondas exercitam todas as filas comuns/protegidas, pipeline protegido,
alocação e orçamento seguro, recusa de mmap, matrizes cooperativas FP16/FP32
em subgrupos 32/64, sessões GPA, sete casos de layouts e apresentações Android.

`bcn-bc1s-tight.log` registra uma diferença contra a aproximação CPU.
A comparação final usa o stock como referência, sem aumentar tolerância:
`bc123-review.json` e `bc123/` preservam os oito pares exatos.
`bcn-bc4-linear.log` usava texels sem filtragem como gabarito; o probe corrigido
aplica a interpolação bilinear e `bcn-bc4-linear-v2.log` passou com delta máximo 1.
As tentativas anteriores são preservadas como erros do gabarito, não somadas
ao conjunto PASS. Os dois controles de min/max são SKIP, sem submissão dessa
operação não anunciada.

Os timestamps de estágio do consumidor AImageReader foram indisponíveis
(`0`), com oito IDs/resultados válidos. Não houve teste de scanout físico.
A prova externa BC4 de bloco `80 80 00 00 00 00 00 00` foi invalidada pelo
usuário como prova do codec nativo; a emulação Vulkan é testada com endpoints
diferentes e seletores variados. Jogos/CTS estão fora desta bateria.

O perfil foi atualizado apenas para registrar o PASS depois dos testes.
`test-profile.json` e `release-profile.json` têm os mesmos hashes dos fontes
e patches; o build confirmou que o binário permaneceu idêntico.
[Build](public/driver-build.json) · [Sondas](public/parity-probes-build.json)
· [BCn final](public/bcn-probes-build.json) · [BCn anterior](public/bcn-probes-before-filter-build.json)
· [Detalhes do perfil](../../../../quasar/radv-integration/magellan-quasar4-parity/README.md).

Os nomes sem `public/` identificam originais locais. As derivadas públicas preservam hashes de origem e removem identificadores do dispositivo; `public/publication.json` registra essa transformação.
