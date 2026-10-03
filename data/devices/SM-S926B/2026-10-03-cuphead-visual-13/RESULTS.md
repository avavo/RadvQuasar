# Cuphead visual — bisseção ao vivo, 2026-10-03

Estado da correção: **OPEN**. Produção continua 0001–0022. Só Cuphead.

## Evidência desta rodada

ADB reconectado; processo Cuphead PID18669 no Ludashi. Maps e banner confirmam
`diag6-visual1`, não apenas um ZIP instalado. Captura da tela de título
reproduz listras coloridas e imagem lavada com DXVK2.3. O log da abertura
confirma GPL desativado. Não se coletaram SHA do SO nem novas versões do sistema.

Controle inicialmente ausente. `dump` foi carregado (`QV_CTL`) e produziu
SPIR-V/NIR/programa ACO de sete grupos ativos: 42 arquivos de seis tipos por
grupo (vs/fs × spv/nir/asm). `.asm` é print_program, não disassembly binário.

Cada controle de omissão teve confirmação `skipped` no logger; após os testes,
controle neutro (`skip` vazio / `invert 0`) restabelecido. Nenhum jogo foi
encerrado automaticamente. Nenhuma opção do launcher/DXVK foi mudada aqui.

| Grupo FS | Observação ao omitir | Limite |
| --- | --- | --- |
| `7d32ff09ddbb3d38` | Cenário/personagens desaparecem; ruído sobrevive | Localiza conteúdo de cena, não causa do ruído |
| `9225c68c9dde5ed9` | HUD DXVK desaparece; parte do frame fica preta | Não é um controle com frame íntegro |
| `f872e3e40bd7db5a` | Ruído permanece | Omissão de grupo, não draw individual |
| `e8dc681fc8866668` | Ruído permanece; faixa do frame fica preta | Passe de amostragem/convolução; intermediários rompidos |
| `0234498a5dc6de29` | Frame do jogo fica preto | Convolução/gamma; não elimina causa upstream |
| `deb965207cafb478` | Imagem permanece | Shader de present/texel fetch; intermediário pode persistir |
| `20ff93b1dd02824f` | A imagem do jogo congela com ruído anterior | **Não refuta este shader** |

## Controle adicional do congelamento

Mantendo só a omissão `20ff…`, duas capturas separadas por três segundos
foram idênticas em **todos** os pixels RGB do retângulo
`x=[210,850), y=[120,460)` (217600 pixels; diferença máxima e média =0).
Após neutralizar a omissão, a diferença média absoluta contra a captura
congelada foi25,0193 níveis RGB na mesma região. Essa região não inclui
o HUD superior; contém parte dos controles transparentes invariantes.

**PROVEN no cenário delimitado:** a omissão deste grupo congela o conteúdo
observado; persistência visual nesse controle não o inocenta.
**SUPPORTED:** o passe combina duas texturas com amostras em coordenadas
deslocadas e RGB separados, conforme o NIR capturado.
**OPEN:** texture/sampler, constantes, interpolação, endereço, formato,
blend ou outra etapa causadora. Não existe patch visual justificado ainda.

## visual2 preparado

[Delta](../../../../quasar/radv-integration/mesa-26.3-devel/cuphead-visual2-20261003/README.md)
sobre visual1: snapshot CPU do estado ligado, palavras de descriptors,
alvo/viewport/cor/blend e código shader em `.bin`. Não lê conteúdo GPU nem
altera o programa do jogo. Estado fotografado antes de emissão completa de
estado: não tratar campos CPU como leitura dos registradores do hardware.

Replay22+5/114 **PASS**; build Android/AArch64 **PASS** (830 etapas; cache
revalidado após repor dependências isoladas de build). ZIP com dois membros
na raiz, `meta.json` e `vulkan.quasar.so`; enviado ao Download do telefone.
**Carregamento/Cuphead visual2 NOT TESTED até nova abertura pelo usuário.**
Regressão GPU220/AHB/CTS **não executada** nesta rodada com o jogo aberto.
Testes host e replay não são validação visual ou estabilidade do Cuphead.

## Preservação

Capturas, logs completos e shaders privados em output local ignorado
`quasar/build-cuphead-visual-20261003-01/`. Não publicar shaders extraídos
do jogo ou todo o environment do launcher. Este resumo não contém esses dados.

[Milestone/continuidade](../../../../docs/investigations/cuphead-0.2.3/README.md).
