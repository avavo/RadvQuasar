# Quasar v0.1.8 / 0018

Posterior: no Ludashi, este SO identificado por hash também perdeu o device
em Cuphead DX11/x64 e GTA DX9/x86; screenshots mostram corrupção. Stock sem
loss na janela, sem artefatos pelo relato. [Evidência](../../../data/devices/SM-S926B/2026-10-01-winlator-games-05/RESULTS.md).
ZIP/SO não alterados; diag1 continua não testado nesses jogos.

Pacote novo; não substitui 0.1.7/r2. ID **Quasar-v0.1.8-0018**, Mesa
26.3.0-devel `e1f3f372` + 0001–0018; API mínima 34, autores Avavo/Soula.
Metadados em [meta.json](meta.json). ZIP/SO são outputs locais ignorados.

`C:/Users/usuario/Downloads/AMD_RADV_Quasar_v0.1.8.zip`:
4387101 bytes, SHA-256
`3543999c6ba8f521e4e41cdf4a1940380a966d4fd143161a692b4a2c5b2aa086`.
Raiz: apenas `meta.json` e `vulkan.quasar.so`. SO stripped: 18261432 bytes,
SHA `b2012f5c0050444aa79515bd15983af4420578c43644cc9022626a08a4450bec`.
Reaberto e verificado contra o SO gerado com `llvm-strip --strip-unneeded`.
Gerado inicialmente como `AMD_RADV_Quasar_v0.1.8-0018.zip`; encontrado
depois com o nome acima, bytes/hash idênticos. A renomeação não muda o driver.
Reempacotar combinando estes metadados e o SO de hash acima, sem subpasta;
timestamps/compressor podem mudar o hash do ZIP, não a identidade do SO.

0018 corrige **import FD de memória GPU 32-bit**, comprovado nativamente
no S926B, sem root. 13 PASS/1 SKIP na matriz descriptor, 220/220 contra
0017, 210/220 contra stock, ABI/P6 e AHB preservados.
**GTA SA continua TESTED / FAIL:** o novo pacote foi carregado e perdeu
o device tanto com descriptor buffers ativos quanto efetivamente desligados.
Não anunciar correção de gameplay ou compatibilidade geral.
[Fix, evidência e limites](../../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md).

Para diagnóstico do jogo, a variável é **nome `DXVK_CONFIG`**, valor
`dxvk.enableDescriptorBuffer = False`. Não criar uma variável chamada
`dxvk.enableDescriptorBuffer`; verificar `descriptorBuffer : 0` no novo
lançamento. Desativar sozinho já foi testado e falhou; Memory Resource
Type `opaque` com buffers off foi coletado depois e também falhou.
Agora há [pacote diag1 separado](../0018-diag1/README.md) para registrar
a primeira falha, mantendo a configuração. Este ZIP 0018 não foi alterado.
O texto pending do meta reflete o momento de geração do ZIP; os testes
do usuário ocorreram depois. Não houve reempacotamento após o teste.
