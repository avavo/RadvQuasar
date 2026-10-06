# 0032 — port BCn → ASTC dentro do RADV/Quasar

Aplicar depois de 0001–0031 sobre Mesa `e1f3f372` (`26.3.0-devel`).
**IMPLEMENTED / PROVEN no subconjunto UNORM exercitado. Experimental, desligado por padrão.**
Não contém a mudança de esperas do perf1 nem instala um Wrapper externo.
[Evidência e qualidade](../../../../data/devices/SM-S926B/2026-10-05-astc-port-31/RESULTS.md) ·
[estudo das fontes](../../../../docs/references/bcn-astc-transcode.md).

[Continuação no aparelho](../../../../data/devices/SM-S926B/2026-10-05-astc-device-32/RESULTS.md):
sampling UNORM 4/4 e transcode BC4/5/7 executados sem novos contadores;
perda host prevista confirmada. Qualidade geral não aprovada; o restante
do escopo continua aberto. O jogo observado não ativou as flags ASTC.

## Integração

O decoder BC existente alimenta um encoder ASTC 4×4 na mesma invocação compute.
Não há imagem intermediária RGBA, segundo dispatch ou download para CPU.
O plano original BC permanece para cópias/readback; o plano oculto guarda ASTC.
Alocação, seleção do pipeline, view de escrita e descritor de sampling usam
o formato **real do plano**, não um mapeamento global divergente.

| Origem | Destino experimental | Default / fallback |
| --- | --- | --- |
| BC4 UNORM 2D | ASTC 4×4, luminância | R8 UNORM |
| BC5 UNORM 2D | ASTC 4×4 dual-plane, R/luminância + G/alfa | RG8 UNORM |
| BC7 UNORM/sRGB 2D | ASTC 4×4 UNORM/sRGB, alfa independente quando presente | RGBA8 UNORM/sRGB |
| BC4/5 SNORM | Não transcodificado | R8/RG8 SNORM |
| BC6H unsigned/signed | Não transcodificado | RGBA16F, sem clamp de HDR/negativos |
| BC1–BC3 | Não alterado | Decoder nativo |
| BCn 3D | Não transcodificado | Emulação exata existente |

BC5 compõe os swizzles do aplicativo com `(R,A,0,1)` do carrier; BC4 com
`(R,0,0,1)`. BC7 conserva a interpretação sRGB da view. Blocos parciais repetem
o último texel válido. Variantes, especialização e UUID/chave de cache distinguem
o caminho novo; estado compute/barreiras/drenos existentes são preservados.

O bit packer/encoder inteiro é compartilhado entre C++ host e GLSL. A base
MIT de Lee Gao vem de `bcn_layer`, não de um `.so` externo. As correções locais
incluem dual-plane para RG independentes, alfa independente e bordas parciais.
[Licença e atribuição](LICENSE-astc.txt).

## Ativação futura, depois do controle nativo

`RADV_XCLIPSE_NATIVE_ASTC=1` permite testar **somente** o sampling nativo de
ASTC 4×4 UNORM/sRGB, sem trocar os planos BC. Os códigos T# 133/161 vieram
da referência JimVulkan/920: **133/UNORM passou no controle 4/4; 161/sRGB
continua NOT TESTED** no 940.

`RADV_XCLIPSE_BC_TRANSCODE_ASTC=1` habilita tanto esse descriptor quanto os
carriers BC4/5/7 acima. Ausente, vazio, `0` ou qualquer outro valor mantêm
o caminho geom8. As flags só são lidas na criação do dispositivo físico e
só têm efeito no Xclipse 940. Não anunciar outros footprints ou ASTC HDR nativos.

Não usar `BCN_TRANSCODE_TO_ASTC` como alias: essa variável pertence à camada
externa e poderia ativar duas conversões. Um Wrapper que força emulação por
driverID pode impedir que o BC chegue ao Quasar; conferir esse caminho antes
de interpretar qualquer resultado do launcher. Não alteramos o launcher.

## Limites de qualidade e conclusão

ASTC é recodificação **com perda**. O encoder rápido é single-partition; não
reproduz todos os subconjuntos/modos do BC7. No corpus sintético adversarial
o erro máximo foi 10/255 em BC4, 37/255 em BC5 e 161–171/255 em BC7.
Isto não é um teste de texturas do RDR2, mas já impede promover qualidade geral.
BC6H e SNORM não receberam ASTC: achatar seus valores para RGBA8 seria errado.

Compilação Android, replay e oráculo Arm passaram; depois sampling UNORM e
transcode BC4/5/7 foram executados no 940. sRGB no sampler,
mips/arrays/cópias, estado após meta, qualidade em texturas reais, memória,
throughput e FPS continuam **NOT TESTED** nesta alteração. Não transferir os
540 PASS do geom8 para ASTC. Não há fix comprovado do ERR_GFX_STATE do perf1.
