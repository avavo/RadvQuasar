# BC6H → ASTC HDR: evidência do protótipo — 19/10/2026

[Implementação, qualidade e limite de amostragem](../../docs/investigations/bc6h-astc-hdr-prototype-20261019.md).
[Manifesto dos fontes](../../quasar/radv-integration/bc6h-astc-hdr-prototype-20261019/manifest.json).

O encoder novo passa no host e em compute no Xclipse 940. Esta evidência
**não valida amostragem ASTC HDR nem integração do carrier BC6H no driver**.

| Registro | Resultado e escopo |
| --- | --- |
| [host.json](host.json), [host.log](host.log) | 34.304 blocos HDR conferidos com Arm; 31.744 constantes FP16 exatas; qualidade lossy separada |
| [device.json](device.json), [compute](encoder-compute.log) | 3.585 casos GPU idênticos ao host, guardas intactas; 1.961 blocos aceitos decodificados pela Arm |
| [stock](query-stock.log), [Quasar](query-quasar.log) | HDR=0; formatos ASTC 4×4/8×8 SFLOAT sem sampled/filter/transfer-dst |
| [Diagnóstico LDR](hdr-payload-in-ldr-view.log) | Payload HDR em imagem LDR retorna cor de erro; 704 componentes divergentes, sem violação de guarda |
| [Origem do oráculo](oracle-provenance.json) | Arm astcenc 5.7.0, executável oficial e archive fixados por hash |
| [Publicação](publication.json) | Hashes dos arquivos públicos e verificação de links/privacidade |

O atlas GPU tem sete repetições apenas para completar a última linha de blocos.
Essas repetições não aumentam a contagem de 1.961 casos aceitos.
Os seis contadores de falha são iguais antes/depois: GHG/GTO já eram 29,
os demais eram zero. GPU entre 40 e 49 °C,
bateria entre 35.5 e 35.5 °C, sem pausas por limiares.

Driver utilizado: `be9474f98cf080e0bfdc4b9dc2e134dfbf9e9df5d18168c304b9960869a1de7a`.
É a biblioteca otimizada anterior. O novo SPIR-V, de 29.392 bytes, é carregado
pela ferramenta independente, sem alterar a seleção do driver em aplicativos.
Não há uma nova biblioteca ou ZIP com suporte HDR habilitado.

As consultas de formatos não demonstram impossibilidade física do hardware.
O teste pelo leitor LDR também não substitui um teste de amostragem nativa HDR.
O próximo requisito de integração é obter um caminho nativo correto para HDR;
a precisão dos blocos irregulares ainda exige melhorias do encoder.
Não há alegação de economia de RAM em jogo, aumento de FPS ou qualidade geral.

Os logs e JSONs publicados foram revisados para retirar identificadores privados.
Não contêm IP, serial ou caminho de usuário; os resultados de origem ficam
identificados por seus hashes. Binários, buffers de entrada/saída, EXRs e atlas
continuam locais e podem ser regenerados pelos dois scripts de teste.
