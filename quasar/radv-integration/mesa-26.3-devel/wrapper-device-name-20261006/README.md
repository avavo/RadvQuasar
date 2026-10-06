# 0039 — identificação Xclipse 940 para camadas BCn por nome

Aplicar depois de 0001–0038. Candidato [perf6-r2](../../../../packages/quasar940-adrenotools/perf6-r2/README.md).
Complementa o 0024; não o substitui nem reverte as correções GPU/BCn.

## Causa delimitada

O Cuphead voltou a apresentar listras no perf6 original, agora sob
`com.winlator.vanilla`. O A/B de `RADV_XCLIPSE_DRIVER_ID=samsung` não resolveu;
o log confirma que o ID foi efetivamente aplicado. Na biblioteca **realmente
instalada** neste launcher, `is_supported_bcn_format` consulta
`is_xclipse(deviceName)`, não o driverID, para manter BC1–BC3 nativos.
`is_xclipse` transforma o nome para minúsculas e procura `xclipse`.
Ela não intercepta `vkCmdCopyBufferToImage2`.

O nome introduzido pelo 0005 era `Quasar MAGELLAN Mesa 26.3.0-devel`.
Não passa pelo predicado, mesmo com ID Samsung. A camada emula BC3 como RGBA8,
mas os uploads core chegam sem decode. É a mesma classe comprovada na 0.2.3,
com um critério de seleção diferente. Não confundir esta biblioteca com a
camada baseada em driverID do Ludashi validada em 03/10.

## Correção mínima

Somente `radv_physical_device.c`: no 940 o nome passa a ser
`Quasar Xclipse 940 MAGELLAN Mesa 26.3.0-devel`. Preserva a marca Quasar,
a identificação real de hardware, o driverID do 0024, os overrides drirc e
os nomes dos demais modelos. Não muda formatos/capabilities, shaders,
sincronização, ASTC, alocação, PWS, scratch ou esperas. Nenhum arquivo do
launcher/layer foi substituído e nenhuma configuração global foi alterada.

## Evidência e limites

O teste CPU chama por dlsym o predicado da biblioteca instalada: rejeita os
dois nomes atuais (direto/Wrapper) e aceita os dois nomes com Xclipse 940.
A/B GPU entre perf6-r1 e perf6-r2, cache desligado e ADPF off nos dois:
BC3 tight/core sai de **16384/16384 pixels errados** para **wrong=0**.
Legacy passa nos dois; o candidato produz exatamente o mesmo readback
legacy/core e Samsung. Guards intactos e seis contadores SGPU estáveis.

**PROVEN:** falha de seleção por nome e sua relação causal com a corrupção
no reproducer BC3/core, nos componentes capturados. Não é hipótese de ISA.
**IMPLEMENTED:** patch, replay/build e candidato distribuível.
**TESTED / FAIL no Cuphead:** duas aberturas ainda mostram corrupção. O log
confirma BC3 nativo e o nome novo; a seleção corrigida não é explicação
suficiente para a falha restante. **OPEN:** sua causa e a validação de todos
os cenários; não transferir PASS da sonda para o jogo.
BC4–BC7/ASTC e launchers com outras camadas continuam com seus limites próprios.

[Resultados, matriz stock e controles](../../../../data/devices/SM-S926B/2026-10-06-cuphead-name-35/RESULTS.md).
