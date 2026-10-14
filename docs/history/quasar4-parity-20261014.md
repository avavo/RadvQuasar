# Quasar 4 Paridade — registro de 14/10/2026

A entrega v0.2.7 reúne a classificação integrada e a expansão de capacidades
sobre a série Quasar 4/Compat 9. [Perfil completo](../../quasar/radv-integration/magellan-quasar4-parity/README.md)
e [estado vigente](../current-status.md) definem os defaults atuais; registros
anteriores descrevem os binários de suas próprias datas.

## Sucessão dos perfis

| Etapa | Papel nesta entrega |
| --- | --- |
| MAGELLAN 940 | Base consolidada sobre Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, reconhecimento 940, ACO, políticas CPU/memória |
| Formatos P0/P1 e P2/P3 — 12/10 | RGB8, host transfer, validação P010 AHB e flags de formatos; [P0/P1](../investigations/format-p01-20261012.md), [P2/P3](../investigations/format-p23-20261012.md) |
| Quasar 4 / Throughput | Quatro extensões privadas e sucessão dos controles CPU/ADPF/flush; são resultados datados, não promessa de FPS |
| Compat 5–9 — 12–13/10 | Deltas de compatibilidade/diagnóstico que integram o ancestral do pacote Paridade |
| Integrada — 14/10 | Altera classificação Vulkan para valor 1, preservando os outros campos do perfil pai |
| Paridade — 14/10 | União de 13 extensões RADV/stock, família única com quatro filas, proteção Samsung, matrizes ALU, GPA timing e layouts |

O manifest Paridade fixa 23 patches e hashes de 154 arquivos finais. Aplicar
a série completa até `0021`; não executar os primeiros patches experimentais
isoladamente. A ABI de cache foi separada como
`quasar-parity-abi-samsung-secure-unified-v4`.

## Resultado e limites

Driver entregue:
`9ee251468de4fceda84a086a39ef7c2ec4afda0f8d57bce310132bcc3e7d44c5`.
ZIP AdrenoTools:
`274c71b1296dba9335e6bb557b7ba8cd475d76ee2f55c0b35f86b7a4b408f2bc`.
São dois arquivos na raiz: `meta.json` e `vulkan.quasar.so`.
As cópias no PC e no Download do SM-S926B foram conferidas. A seleção do
driver não foi alterada por essa transferência.

Há 33 registros PASS, incluindo consultas, alocações, submissões e readbacks;
oito pares nativos BC1–BC3 exatos contra Samsung; dois controles min/max SKIP.
GPA passou em clone/reset/reutilização de comandos. Matrizes FP16/FP32 em
subgrupos 32/64 passaram nos 256 valores. Sete casos de layouts foram
conferidos. Apresentação usou BufferQueue/AImageReader com pixels verificados.
Os timestamps de estágio `0` significam indisponibilidade; não houve medição
de scanout físico. Contadores de erro permaneceram no valor anterior.

A revisão anterior de 232 pares / 464 execuções usa
`a1922a7f8ad2986a77183ccfcfa82e49c1ddcb8d4f2000cb70a72294930fa1b0`.
O texto inicialmente apontava outro hash; foi corrigido conferindo as matrizes
core e legacy/KHR. Essa revisão não foi transferida como bateria completa do
binário entregue. [BC1–BC3](../investigations/bc123-review-20261014.md).

Os 16 BCn são exportados, mas BC4–BC7 usam computação e backing sem compressão.
ASTC é opt-in na Paridade. A tentativa de copiar o bit min/max do outro RADV
não validou a operação e foi revertida. Não há alegação de decodificação nativa
BC4–BC7, aceleração WMMA, contadores GPA, melhoria de FPS ou conformidade CTS.

## Negativos preservados e contraprova

1. Memória protegida via GEM criptografado genérico reiniciou/travou o celular.
   O stock revelou o heap `/dev/dma_heap/system-secure-gpu_buffer-secure`.
   Esse caminho foi implementado para recursos e buffers internos protegidos,
   sem fallback genérico, e passou nas quatro filas. Os 64 MiB têm função
   para proteção; não são RAM extra para jogos.
2. O descritor experimental BC4 gerou saída inválida/erros. As tentativas
   foram interrompidas; não provam ausência do codec no silício.
3. O resultado externo `BC4=PASS` usou `80 80 00 00 00 00 00 00`: endpoints
   iguais e seletores zero. O usuário invalidou esse resultado como prova de
   decodificação real. Código/log completo não foi fornecido aqui; suporte
   nativo permanece inconclusivo. Os testes Vulkan da emulação usam endpoints
   diferentes e seletores variados.
4. A aproximação CPU do BC1 sRGB não coincidia com o decoder nativo; o controle
   final compara pixels ao stock com tolerância zero. O teste BC4 linear usava
   texels sem filtragem como gabarito; a referência bilinear corrigida passou.
   Nenhum desses resultados anteriores foi contado no conjunto PASS final.

## Reprodução e publicação

[Build](../../quasar/BUILDING.md), scripts e patch chain são versionados.
As [derivadas públicas finais](../../data/devices/SM-S926B/2026-10-14-parity-final/public/validation.json)
e as [matrizes nativas](../../data/devices/SM-S926B/2026-10-14-bc123-review/public/validation.json)
mantêm hashes dos originais locais. `public/publication.json` registra os
arquivos derivados e a sanitização. Logs privados, números de série, traces
de jogos, bibliotecas/ZIPs de build e snapshots auxiliares permanecem locais.
As derivadas não substituem os originais usados pelos verificadores.

Para reproduzir um novo binário, preparar um checkout limpo da base, aplicar
o manifest Paridade, compilar e validar seu próprio hash. Testes de jogos,
CTS, scanout, pressão global do heap protegido e correção dos materiais do
RE2 seguem pendentes. [Próximos passos](../../ROADMAP.md).
