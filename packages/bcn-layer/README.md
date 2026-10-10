# bcn_layer para o Ludashi no Quasar

A camada `VK_LAYER_BCN_BCnLayer` (`files/imagefs/usr/lib/libbcn_layer.so`) do
Ludashi vem de [leegao/bcn_layer](https://github.com/leegao/bcn_layer) (MIT). Não
faz parte do driver Quasar. A causa do glitch do Cuphead e a evidência estão em
[RESULTS](../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).

**Estado atual:** com visual5/geom2 e 0024, não é necessário substituir essa
camada para BC1–BC3: ficam nativos com Wrapper modo 3 e auto, como no stock.
[Controle 2026-10-04 concluído](../../data/devices/SM-S926B/2026-10-04-bcn-native-closure-18/RESULTS.md):
120/120 pares BC1 RGB/RGBA, BC2/BC3 UNORM/sRGB exatos contra Samsung com
a camada original. Não há patch nativo BC1–BC3 novo ou troca da camada instalada.

**BC4–BC7 com DXVK 2.x (2026-10-09, RE2):** a camada do Winlator vanilla
(sha `6ab82018…`, sem hook de `copy2`) quebra todo upload BC4–BC7 do DXVK
2.7.1, gerando listras, e converte sRGB em UNORM. O 940 não decodifica BC4–BC7
nativamente (leitura direta volta zero). O [0003](0003-dxvk-transfer-src.patch),
aplicado sobre 0001+0002, aceita o `TRANSFER_SRC` que o DXVK põe em toda
textura e descarta, com log, cópias que sairiam de imagens emuladas para
buffer ou para formato não comprimido. Pelo Wrapper, testado em diretório
privado: todos os formatos emulados PASS em legacy/core/KHR; BC1–BC3 nativos
idênticos. **Não instalado; jogo NOT TESTED.**
[Resultados](../../data/devices/SM-S926B/2026-10-09-re2-bc7-srv-38/RESULTS.md).

O [0002](EXPERIMENTAL.md) é **experimental, opt-in, sem substituir a camada
original e não incluído no geom2**. O [geom3](../quasar940-adrenotools/geom3/README.md)
inclui essa biblioteca adicional; seleção do ZIP não a ativa automaticamente.
Estado compute final 1260/1260; matriz final interrompida por queda do ADB,
BC4–BC7 finais NOT PROVEN e jogos NOT TESTED. Não transferir seus resultados
para a camada original do launcher.
O restante deste README descreve o 0001 e o problema histórico anterior ao 0024.

| Build | Origem | O que muda no Quasar |
| --- | --- | --- |
| instalada pelo Ludashi, antes do 0024/ID RADV | equivalente a `9236231` | BC1–BC7 emulados; ignora `vkCmdCopyBufferToImage2`, o upload do DXVK 2.x → glitch |
| `20a3411` | upstream sem mudanças | corrige o copy2; BC1–BC7 continuam emulados pela camada |
| `20a3411` + [`0001-native-s3tc-radv.patch`](0001-native-s3tc-radv.patch) | este repositório | igual ao stock: BC1–BC3 nativos no decodificador do Xclipse, BC4–BC7 pela camada |

## O patch

Com `BCN_COMPUTE_AUTO=1`, a camada só deixa BC1–BC3 nativos quando o ID do driver
é o Samsung. O Wrapper (`libvulkan_wrapper.so`, `WRAPPER_EMULATE_BCN=3`) tem a
mesma regra. O Quasar (RADV) roda no mesmo hardware, mas caía na emulação.

O patch trata o RADV como o Samsung para BC1–BC3, com duas condições:

- o driver reporta sampled + filter linear + transfer dst para o formato;
- `WRAPPER_EMULATE_BCN=0`, ou seja, o Wrapper abaixo não emula BCn.

Sem `WRAPPER_EMULATE_BCN=0`, a camada se comporta exatamente como `20a3411`. A
condição existe porque, no modo 3, o Wrapper responde à consulta de formato com a
própria emulação e mandaria BC1–BC3 para o caminho de CPU dele. Esse caminho
falhou no probe com upload copy2, com padding e com mips, e derrubou o processo
uma vez. Outros drivers (Samsung, Adreno, Turnip, Mali) não mudam.

## Build e instalação histórica do 0001

```bash
bash quasar/scripts/build-bcn-layer.sh <checkout bcn_layer em 20a3411 + patch> <saída>
```

Instalação: copiar `libbcn_layer.so` para `files/imagefs/usr/lib/` do Ludashi via
`run-as com.ludashi.benchmark`, guardando o original. Para o modo igual ao stock,
adicionar `WRAPPER_EMULATE_BCN=0` às variáveis de ambiente do container. Uma
atualização ou reinstalação do imagefs pelo Ludashi pode restaurar a camada antiga.
Esse procedimento não é necessário para os BC1–BC3 do pacote atual com 0024.
Não aplicar ao candidato 0002; seus testes devem ficar em diretório isolado.

## Limites

- Na base `20a3411`/0001, aliases `…KHR` não são interceptados. No stock, o probe khr
  com BC4 gerou page fault e hang de GPU (`GPF_S`/`GHG_S` 0→1): os blocos crus
  são copiados para a imagem RGBA8 substituta, maior que o buffer. O DXVK 2.3 usa
  só os nomes core. Registrado para 0.2.4.
  Isso afeta a emulação; não invalida os BC1–BC3 nativos validados. O 0002
  implementa hooks KHR, mas ainda não é substituição de produção.
- `WRAPPER_EMULATE_BCN=0` desliga toda a emulação BCn do Wrapper. Se a camada
  for desativada (`bcnEmulationType` diferente de compute), BC4–BC7 ficam sem
  suporte no Quasar.
