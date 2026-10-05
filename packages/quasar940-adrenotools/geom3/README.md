# v0.2.5-geom3 — pacote experimental BCn

`AMD_RADV_Quasar_v0.2.5_geom3.zip` contém o **ICD geom2 sem alterações** e
uma camada BCn adicional, **opt-in**. Não é um novo fix de geometria/Mesa.
BC1–BC3 continuam nativos com o 0024; as alterações extras tratam a emulação
BC4–BC7 da camada externa. O BC6 também está incluído nesse intervalo.

Layout do ZIP:

```text
meta.json
vulkan.quasar.so           # mesmo ICD do geom2
README.md
activation-ludashi.txt
bcn/
  libbcn_layer.so          # 20a3411 + 0001 + 0002 experimental
  libbcn_layer.json
  LICENSE
  LICENSE-decoder-shaders.txt
```

**Importar/selecionar o ZIP só seleciona o ICD.** Os launchers não têm um
contrato comum para instalar/ativar os arquivos `bcn/`; alguns nem os extraem.
Sem ativação explícita da camada, este pacote se comporta como o geom2.
Não prometer suporte uniforme entre Winlator/GameNative por causa do nome do ZIP.

## Ativação isolada no Ludashi conectado

A camada foi copiada via ADB para um diretório privado de teste do app
`com.ludashi.benchmark`, sem substituir a biblioteca original:

```text
/data/user/0/com.ludashi.benchmark/files/quasar-geom3-bcn/layer
```

Importar o ZIP, selecionar geom3 e configurar **somente no container de teste**
as variáveis de [activation-ludashi.txt](activation-ludashi.txt). Não modificar
o imagefs original. O manifesto usa `./libbcn_layer.so` deliberadamente: um
basename sem caminho relativo já fez o loader escolher a camada antiga.

Em outro app/aparelho, primeiro copiar o conteúdo de `bcn/` para um diretório
legível pelo processo desse launcher e criar uma pasta vazia para a busca de
camadas implícitas. Substituir os dois caminhos das variáveis pelos reais.
Não usar o caminho privado do Ludashi em outro app. Se o launcher sobrescrever
essas variáveis, a seleção do ZIP não basta; confirmar a biblioteca carregada
pelo log `VK_LOADER_DEBUG=layer` antes de atribuir um resultado ao candidato.

Para voltar ao geom2: remover as variáveis adicionadas e selecionar geom2.
Não apagar/substituir a camada original do launcher. Estes arquivos extras
não mudam configurações automaticamente.

## O que foi validado nesta revisão

- Staging CPU Android: **7/7 PASS**, `gpu_tested=0`.
- Preservação de estado compute no S926B: **1260/1260 dispatches PASS**,
  legacy/core/KHR, dois sets, offsets dinâmicos, pushes parciais e resets;
  `wrong=0`, `guard_violations=0`, fixture revisado com barreiras.
- Matriz final de formatos: **INCOMPLETE**, interrompida por desconexão ADB
  depois de 36 casos nativos BC1–BC3. Não certifica BC4–BC7 desta revisão.
  Diferenças de até dois níveis contra o oracle CPU dos formatos nativos
  não são PASS; falta o controle Samsung da revisão final.
- Jogos, estabilidade/performance e regressão 220/220 com esta camada:
  **NOT TESTED**. Não transferir os resultados das builds anteriores.

## Limites importantes

O candidato rejeita, em emulação, transfer-src/readback de blocos comprimidos,
storage/attachments, transfer-only queue, sparse/linear, block-texel views,
cadeias pNext desconhecidas e estado de push descriptors não restaurável.
**Pode impedir jogos de abrir**, inclusive quando pedem transfer-src para uma
textura amostrada. Descriptor buffer, shader objects, arrays/3D, secondary CB,
concorrência e custo do histórico de estado continuam NOT PROVEN/NOT TESTED.

Não é um pacote de produção nem prova de correção do RDR2. Vulkan 1.4 é
herdado do ICD geom2; **227 extensões continuam OPEN** (223 ICD / 209 Wrapper
na medição anterior), sem inflação de capabilities.

[Evidência geom3](../../../data/devices/SM-S926B/2026-10-04-geom3-bcn-19/RESULTS.md) ·
[candidato 0002 e mudanças](../../bcn-layer/EXPERIMENTAL.md) ·
[geom2/0025](../geom2/README.md).

## Build do pacote (offline, sem instalar)

```powershell
./quasar/scripts/build-geom3-package.ps1 -DriverSo <geom2-so> -LayerBuild <build-bcn> -LayerSource <replay-bcn> -Output <nova-saida>
```

O helper recusa saída existente, verifica metadados, ELF AArch64 e os bytes
empacotados. Esses checks são integridade de pacote, não validação Vulkan/GPU.
ZIP/SO permanecem outputs locais ignorados pelo Git.
