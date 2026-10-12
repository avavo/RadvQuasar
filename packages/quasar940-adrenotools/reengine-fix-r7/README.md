# reengine fix r7

ICD Android AArch64 para Xclipse 940, compilado em 10/10/2026.
O RE2 abriu em DX12 com o pacote instalado, mas o usuário confirmou que
os defeitos de roupa, cabelo e plantas continuam. Não é uma correção
completa desses materiais nem uma solução confirmada da assertion do amigo.

ZIP: `dist/RADV_Quasar_v0.2.5_reengine_fix_r7.zip`, também em Downloads.
Contém somente `meta.json` e `vulkan.quasar.so`; nome no metadata:
**reengine fix r7**. Não modifica APK, Wrapper ou `libbcn_layer.so`.

## Configuração mínima de BCn

Selecionar Wrapper e **reengine fix r7** no Winlator e usar:

```text
DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0
```

BC5 UNORM e BC7 UNORM/sRGB 2D usam ASTC 4×4 automaticamente.
Não precisam de `RADV_XCLIPSE_BC7_ASTC=1` nem de driverID explícito:
a identificação Samsung é automática sob o Wrapper. O ZIP não define
variáveis no launcher; as duas acima ainda evitam a emulação antiga.
O contêiner atual foi testado; um contêiner recém-criado não foi testado.

| Formato | Caminho r7 | Motivo |
| --- | --- | --- |
| BC1–BC3 UNORM/sRGB | Nativo, preservado | Sem expansão de memória |
| BC4 UNORM/SNORM | R8/R8 SNORM | ASTC 4×4 ocupa os mesmos bytes do plano R8 |
| BC5 UNORM 2D | ASTC 4×4, R em vermelho e G em alpha internamente | Metade dos bytes do plano RG8; swizzle restitui RG01 |
| BC5 SNORM, imagens 1D/3D | RG8 SNORM ou fallback existente | Preserva precisão e os caminhos não validados em ASTC |
| BC6H UFLOAT/SFLOAT | RGBA16F | Preserva HDR e valores negativos quando presentes |
| BC7 UNORM/sRGB 2D | ASTC 4×4 UNORM/sRGB | Um quarto dos bytes do plano RGBA8 |

A compressão ASTC tem perdas. O encoder ajusta endpoints, pesos e alpha,
preserva alpha 0/255 na suíte de recortes binários e melhora a média de
erro dos corpora testados; não equivale ao BC7 original em todos os blocos.
BC6H não é convertido para ASTC LDR, pois isso descartaria HDR.

Para comparação com o fallback expandido, somente durante um teste:

```text
RADV_XCLIPSE_BC_TRANSCODE_ASTC=0
```

Retirar um antigo `RADV_XCLIPSE_BC7_ASTC=1` ao usar esse controle, pois a
opção específica de BC7 prevalece sobre a global.

## Memória, cache e qualidade

Na consulta real de uma imagem 1024², 2D, um mip, incluindo o plano BCn
original preservado, BC5 ocupa 2 MiB em vez dos 3 MiB da expansão RG8;
BC7 ocupa 2 MiB em vez dos 5 MiB da expansão RGBA8. A r6 já usava esses
2 MiB de BC7 quando ASTC estava ligado. Não somar a mesma economia de novo.
BC4 permanece em 1,5 MiB. Alocação de textura não é a RAM total do Android.

O cache persistente não foi apagado. O log DX12 confirmou leitura do
arquivo `vkd3d-proton.cache` nas aberturas r7. Uma nova compilação do ICD
tem identificação própria; isso evita reutilizar binários incompatíveis.
O perfil DX11 continua com `dxvk.numCompilerThreads=4`, aplicado pelo
atalho, e os ajustes de áudio/entrada foram preservados.

O teste temporário `RADV_TEX_ANISO=0` foi confirmado no processo DX12;
o usuário relatou os mesmos defeitos. A variável foi retirada do atalho
após o teste. O processo aberto mantém seu ambiente até ser encerrado.

[Resultados, fontes e limitações](../../../docs/investigations/re2-r7-bcn-astc-20261010.md).

## Integridade

- ICD: 18.404.432 bytes, SHA256
  `4ed697142b97d3c4f9762a30fb24ac8b6e5608bfff14ed5cf2033e2614f5f2d6`.
- Build ID: `44f034511903349288a76fd96e3d637e5536957b`.
- ZIP SHA256:
  `e4f5007dff7701556088dd7fb10188d02a31426cc2d4c548490bc102ff69b169`.
- Replay 0047–0056: dez patches, dezoito arquivos, iguais ao fonte
  compilado após normalização LF. Diagnóstico ASTC HDR não incluído.

## Coleta do erro de apresentação

No celular que apresentar a assertion, executar pelo PC logo depois do
erro, conservando a janela se possível:

```powershell
& .\quasar\scripts\capture-re2-present-error.ps1 -Adb 'C:\caminho\platform-tools\adb.exe'
```

Se houver mais de um aparelho, passar também `-Serial`.
O script salva os logs disponíveis, versões, mapa do ICD, memória e
imagem em uma nova pasta Downloads. Não fecha o jogo, limpa logs/cache
nem muda configurações persistentes. `run-as` precisa estar habilitado
nesse APK para ler o processo; sem ele a coleta Android ainda funciona.
Um buffer de crash vazio não demonstra ausência de uma exceção tratada pelo Wine.
