# Cuphead diag1, memória e fix 0019 de descriptor pool

Data: 2026-10-01. SM-S926B / Xclipse 940, Android 16, sem root, ADB.
Mesa **26.3.0-devel** base **e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35**.
Workspace canônico `Documents/Quasar`; `Documents/ChatGPT/quasar` é junction
para o mesmo checkout. Não houve root, flash ou mudança de configuração dos jogos.

## Resultado e classificação

**0019 PROVEN no reprodutor nativo:** distingue esgotamento do pool de
fragmentação e elimina o crash reproduzível da camada BCn instalada no Ludashi.
**Não é confirmação de fix do Cuphead/GTA.** A corrupção visual constante
relatada pelo usuário e o timeout do jogo continuam OPEN.

| Caminho | Resultado desta rodada |
| --- | --- |
| Cuphead / diag1, auto/BCn=3 | TESTED / FAIL: corrupção constante pelo relato e DEVICE_LOST registrado |
| Pool esgotado / 0018 | FAIL: 32/32 retornos de fragmentação em vez de falta de espaço |
| Pool esgotado / Samsung e 0019 | PROVEN: OUT_OF_POOL, handles nulos, free/realloc funciona |
| Fragmentação real / 0019 | PROVEN: FRAGMENTED_POOL preservado |
| Wrapper + BCn explícito / 0018 | TESTED / FAIL: BC1 passa, seguinte chamada BC3 dá SIGSEGV CPU |
| Wrapper + BCn explícito / Samsung | PROVEN: uma rodada, 10 readbacks corretos |
| Wrapper + BCn explícito / 0019 | PROVEN: 4 rodadas, 40 readbacks, 256 MiB extras, wrong=0/guards=0 |
| RGBA8 nativo stock/0018/diag1, residente 0/256 MiB | PROVEN no subconjunto: 6 execuções, 192 readbacks, wrong=0/guards=0 |
| 0019 versus 0018 / 57 cenas | PROVEN: 220/220 resultados idênticos |
| 0019 versus Samsung / 57 cenas | PROVEN: 210/220; as 10 diferenças anteriores preservadas |
| 0019 triângulos / AHB / imports | PROVEN: 3/3 por ICD, AHB 14/14, opaque e native-DMA PASS |
| Leak monotônico no Cuphead | NOT PROVEN; snapshot isolado não mede crescimento |
| 0019/diag2 Cuphead/GTA, correção visual/hang | NOT TESTED no fechamento desta entrega |
| diag2 execução GPU | NOT TESTED; usuário retomou o teste, probes concorrentes suspensos |

## 1. Primeiro erro real do Cuphead com diag1

Ludashi `com.ludashi.benchmark`, UID 10456. Host PID **31929**, Wine/Cuphead
PID **491**, não confundir a memória do launcher com a do jogo.
Proton **11.0-2-arm64ec-1**, DXVK **v2.3-1-gplasync**, D3D 11_1,
`WRAPPER_RESOURCE_TYPE=auto`, `WRAPPER_EMULATE_BCN=3`, DXVK info.
SO instalado confere com diag1:
`509b3ee8f391a4ae63bf02627a5e9d19f2f89957a8be9e67b92d5de6b3e95951`.

`Game: Cuphead.exe` às **21:44:16.071**; DEVICE_LOST às **21:46:10.353**:
**114,282 s desde o cabeçalho Game**, não duração medida de gameplay/FPS.
Primeiro marcador às 21:46:10.287:

```text
READY version=diag1 baseline=0018 pid=491 capacity=256
FAULT number=1 pid=491 event=sync.materialize result=-62 errno=62 reason=fd=147 handle=10
sync.materialize.end result=-62 errno=62 elapsed_ns=5081559336
FAULT number=2 pid=491 event=radv.submit result=-4 reason=command_buffers=0 waits=1 signals=1
FAULT number=3 pid=491 event=vk.queue.lost result=-4 reason=radv_queue.c:2074 vkQueueSubmit() failed
```

Os trechos acima são condensados; campos integrais/ordem no
[resumo instrumentado](game/diagnostic-summary.json).
Ring cheio, seq **791755–792010**. Último CS nativo aceito: ctx 1/ring 0,
sequence **34156**, dois IBs (96 e 1632 bytes), ioctl retornou zero.
**Submit aceito não prova conclusão GPU.** Em seguida um zero-submit tenta
exportar/materializar o syncobj 10 da própria queue antes da combinação
com o wait externo; a espera leva ~5,08 s e retorna ETIME.

O helper existente usa WAIT_FOR_SUBMIT em uma espera binária, que também
espera conclusão. Não é evidência de simples ausência de fence criada.
Não aumentamos timeout nem exportamos sem esperar: o workaround existe
para evitar travamento do kernel SGPU. Sem falha de CS ioctl nesse ring;
diag1 só consulta reset quando esse ioctl falha, então não há reset query
que atribua esse timeout a VM fault/reset/shader. Causa física **OPEN**.
Cinco mensagens DXVK device loss são consequência, não cinco causas distintas.

O usuário esclareceu: **corrupção visual é constante**, não apenas algo que
aparece antes do freeze. Separar os dois sintomas na próxima comparação.
[Identidade/janela do lançamento](game/launch-summary.json).

## 2. Memória: pressão observada, leak não demonstrado

Durante o lançamento houve LMKD/reclaim e eventos de low-watermark +
swap-low. Após falhar, snapshots locais da mesma sessão:

- `/proc/meminfo`: MemAvailable 3350368 kB, SwapFree 1612756 kB;
  segunda amostra 3281324/1886824 kB.
- `/sys/kernel/gpu/mem_info`: **PID 491 = 2595823616 bytes (~2,42 GiB)**;
  soma das linhas 2800123904 bytes. Counter SGPU legível sem root.
- `dumpsys meminfo 491`: Graphics 2538920 kB, GL mtrack 2534984 kB,
  total PSS 3266456 kB, swap PSS 254752 kB.
- `/proc/491/status`: VmRSS 475624 kB, VmSwap 256916 kB,
  VmSize 35496820 kB, Threads 78; processo vivo/dormindo depois da perda.
- PSS do host 31929 = 180158 kB **não inclui toda a memória do Wine**.
- `GpuTotal=6711360 kB` de `/proc/meminfo` é outro contador global,
  não VRAM privada do Cuphead nem equivalente direto ao mem_info.

VmSize não é memória residente. Não foi observado kill LMKD do PID 491
nesta sessão. Exit-info LOW_MEMORY 21:23:26/PID27436 é um lançamento
anterior, não o freeze atual. Um snapshot pós-falha não demonstra leak
nem ausência de pressão no momento crítico; falta série temporal +
controle Samsung equivalente do jogo. Não declarar "acabou a RAM".

No probe RGBA8 com 256 MiB extras, contador do próprio PID do Quasar/diag1
ficou estável em 269987840 bytes entre rodadas, caiu a 1552384 após liberar
residentes e a 163840 depois de destruir device. No 0019 + BCn:
270020608 estáveis, depois 1585152/163840. Isso prova teardown e ausência
de crescimento **nessas quatro rodadas do probe**, não no jogo de 2,42 GiB.

## 3. Reprodutor BCn e causa concreta do crash CPU

Binários **instalados** obtidos por run-as, sem substituir biblioteca do app:

| Binário | SHA-256 |
| --- | --- |
| libvulkan_wrapper.so (19020352 bytes) | `fd7e6efc219b63017dab830ccfb58f36d141faaa45b81bf128c7a2e85d0de7dd` |
| libbcn_layer.so | `cbea367dc126fc8d5759c62a1b59133cf7e90e3e01f30398c20a5abdea722327` |

A emulação compute é uma **camada separada**, não os switches presentes
no Wrapper. Manifest `VK_LAYER_BCN_BCnLayer`, `libbcn_layer.so`.
`VK_LAYER_PATH` + ENABLE_BCN_COMPUTE sozinho **não ativou** a camada no
probe fora do ambiente do jogo: dois casos BC foram SKIP. O controle válido
usa `VK_INSTANCE_LAYERS=VK_LAYER_BCN_BCnLayer`, confirmado no callstack
do loader. Não atribuir ativação implícita real no jogo só ao ENV=1.
Referência Wrapper consultada `bba93214209d852033accab92d180717b6348f23`
ajuda a interpretar o caminho, mas não foi provada identidade fonte/binário
com a versão instalada no Ludashi.

Com 0018, RGBA8 e BC1 passaram; na BC3 seguinte houve SIGSEGV CPU, exit 139,
reproduzido duas vezes. Tombstone PID9854, 22:03:34.323, endereço 0x40:

```text
#00 production-0018.so +0xc252e8: radv_update_descriptor_sets_impl (set nulo)
#01 libbcn_layer.so +0x43b28: decompress_bcn_compute
#02 libbcn_layer.so +0x44c04: BCnLayer_CmdCopyBufferToImage
#03 probe +0xd2c4: bcn_round
```

Disassembly da camada: pool FREE_DESCRIPTOR_SET, maxSets=32, mas só
**um storage buffer + uma storage image**. Ela recupera apenas
`VK_ERROR_OUT_OF_POOL_MEMORY`; se receber fragmentação, segue atualizando
set nulo. O RADV 0018 devolve FRAGMENTED_POOL quando simplesmente acabou
espaço na arena. **Este crash CPU não é o timeout GPU do Cuphead às 21:46.**
O fix não torna seguro o erro da camada para toda falha possível; uma
correção defensiva nela exige sua fonte/versão e continua pendente.

Pool realmente sem espaço deve retornar OUT_OF_POOL; falha também precisa
deixar handles nulos. [Contrato Vulkan de vkAllocateDescriptorSets](https://docs.vulkan.org/refpages/latest/refpages/source/vkAllocateDescriptorSets.html).

## 4. Implementação e validação do 0019

[Patch reproduzível](../../../../quasar/radv-integration/mesa-26.3-devel/descriptor-pool-exhaustion-20261001/0019-descriptor-pool-exhaustion.patch),
SHA `1e1bdfd953e2f61d024ea49235f9c01f87c50ee4db04572bfa7f6393b1902158`:

1. Falha de VMA com bytes livres insuficientes → OUT_OF_POOL; espaço total
   suficiente porém fragmentado → FRAGMENTED_POOL.
2. Cleanup do objeto CPU/reserva linear na falha, antes da inserção no pool;
   layout ainda não ganhou ref nesse ponto. Leak desse objeto é defeito
   estático corrigido, não medição de leak do Cuphead.
3. Criação/reset da arena recebe `bo_size`/`pool->size`, não tamanho + offset
   sentinela de 32 bytes. Corrige limite lógico; não houve prova de acesso
   fora do BO físico por esse excesso.

Sem mudar ISA/ACO/NIR/PM4, cache, wave size, features, WSI ou timeout.
0016/RMILAYOUT, 0017/p71e e 0018/VA32 preservados. Probes NDK r29/API34,
`-Wall -Wextra -Werror`; warnings suprimidos só no include legado vk-scenes.

[Pool Samsung](native/pool-stock.log), [0018 FAIL](native/pool-0018.log),
[0019 PASS](native/pool-0019.log): 32 esgotamentos/handles nulos,
free/realloc e fragmentação verdadeira. Sem submit GPU nesse probe.
[Wrapper/BCn 0019](native/wrapper-bcn-0019.log): BC1/BC3, quatro rodadas,
oito casos BC + 32 RGBA8 (64×64, 257×129, 1280×720, 1920×1080),
offset 256 e rowLength/imageHeight com padding, sampling e readback,
256 MiB device-local preenchidos pela GPU; todos pixels e guardas corretos.
Probes incluem fence finita, teardown pós-fence e contador do próprio PID.

Regressão 57 cenas por ICD: 52 DONE/5 SKIP, skips parciais preservados.
[0018 × 0019 220/220](native/scenes-0018-vs-0019.md),
[Samsung × 0019 210/220](native/scenes-stock-vs-0019.md).
Triângulo 3/3 **cada** em stock/0018/0019, wrong=0/guards=0;
AHB 14 PASS/0 FAIL; opaque/native-DMA PASS. Logs em [regression/](regression/),
hashes de todos os 847 outputs (incluindo bins locais) em
[regression-output-hashes.json](regression-output-hashes.json).
ABI/P5/P6 dedicados e P7.2 wave32/wave64 **não repetidos com 0019**;
limites anteriores não promovidos nem declarados resolvidos por essas cenas.

## 5. Build, reprodução, pacotes e entrega

Replay puro **19 patches/102 arquivos PASS**; addon diag2 **19+1/107 PASS**.
[Produção](production-replay.json) / [diag2](diag2-replay.json).
Build incremental final produção 9 ações, diag2 12, sem warnings C/link;
regeneração Meson tem avisos Windows/cross, não build completo zero-warnings.
Dependências pinned recuperadas de tarballs já cacheados: libdrm 2.4.133,
zlib 1.3.1, expat 2.5.0. Tar libdrm avisou sobre symlinks de testes Intel
desabilitados. Archive thin de util stale foi **movido recuperavelmente**
para `quasar/build-image-memory-20261001-v3/old-diag1-util-cache.a`, não apagado;
rebuild criou archive novo. Não houve reset/checkout nem alteração Asahi.

Reproduzir ferramentas, em PowerShell na raiz:

```powershell
./quasar/scripts/build-image-memory-probe.ps1 -Output <diretorio-novo>
```

[Manifest inputs/outputs](native/build-manifest.json). Image probe SHA
`80278eaaf3d86ba0d7419521af40b53c18a5e3ccd408ccde7ff65b2c517b89eb`;
pool probe SHA `057b8824d405f0a17b52bb86635c7b39fbc3b7348bb18e42cf2b20e3f10e6034`.
Build final reproduziu ambos byte a byte em output novo.
Runners versionados `run-image-memory-device.sh` (baseline),
`run-0019-regression-device.sh` e `run-wrapper-image-memory-device.sh`.
O último automatiza o ambiente de teste manual: sintaxe conferida,
**runner novo não executado** porque o usuário iniciou o teste do pacote.
Rodar sob UID do app, com PREFIX apontando `files/imagefs/usr` e
NATIVE_LIBRARY_DIR ao `lib/arm64` instalado, base privada fresca com probe e
SPVs, e ICD absoluto ou `stock`. Não muda configuração do launcher.
BCn é ativado explicitamente só no processo do probe. Timeout externo 45 s,
recusa Cuphead/gta_sa por nome completo (Wine ps não usa apenas basename).
Não executar concorrente ao jogo, nem continuar GPU após erro.

23 testes host PASS: parser diag 7, Winlator 6, logger verifier 4,
verificador matriz 0018 6. Collector já capturou diag1 nesta sessão.
Diag2 reutiliza recorder sem mudança funcional; banner agora 0019/diag2,
parser aceita ambos, sem prefix-match em diag20. Selftest CPU anterior do
diag1 não é um teste GPU da build diag2.

| Pacote | Bytes | SHA-256 |
| --- | --- | --- |
| AMD_RADV_Quasar_v0.1.9.zip | 4387166 | `0ed2d4c1a1fcb0273280eef7098b6ced35b1799bf44a7f0caab2c762ea751a47` |
| SO 0019 puro | 18261512 | `c99b4b6b2b29f320d507e03cbc2f453f06fa725116f8c929d1ba4470a221c903` |
| AMD_RADV_Quasar_v0.1.9-diag2.zip | 4389710 | `3a432f363e560bf0ab232005029dc983e14c67a26c62a016cdae541d24e5d1a8` |
| SO diag2 | 18267096 | `1d1d4da850077feaeac8177b1ee058f9c200ecb852d18ca6d36fa2a41616401e` |

ZIPs reabertos: dois arquivos raiz meta.json/SO, JSON válido, hash do SO
igual ao build. ELF64 AArch64, libdrm estática; deps libhardware, liblog,
libnativewindow, libsync, libm, libdl, libc. Outputs ignorados, versões
antigas preservadas. IDs **Quasar-v0.1.9-0019** / **Quasar-v0.1.9-diag2**.
Diag2 inteiro enviado a `/sdcard/Download/AMD_RADV_Quasar_v0.1.9-diag2.zip`,
hash remoto igual ao PC; nenhuma importação/seleção automática.
O `.so` avulso inicialmente enviado pode ser ignorado; pedido final é ZIP.
Cache Mesa externo termina em **19 + diag2**, não produção pura.

## 6. Logs privados e próximos passos

Logs integrais em outputs ignorados, especialmente
`quasar/build-gta-diag-capture-cuphead-diag1-20261001-02/`:
guest.log 666820 bytes/SHA
`96de543e4c8ea82b2f7d2194b120c5212953f10f421f94b6db87c1070425504e`,
all-logcat 114092859 bytes, meminfo guest/host, proc status, mem_info,
exit-info. Binários extraídos do app e logs de outros apps **não publicados**.
Versionados apenas resumos whitelist, logs nativos controlados e manifests.

Próximo teste do usuário: importar/selecionar diag2 no Ludashi, mesmas
configurações de Cuphead, reportar **artefato constante** e **tempo até hang**
separadamente. Com ADB de volta, coletar sem limpar/fechar automaticamente:

```powershell
./quasar/scripts/collect-gta-diag.ps1 -Package com.ludashi.benchmark -Label cuphead-diag2-20261001-01
```

Se continuar: comparar primeiro erro com diag1, medir memória guest/GPU ao
longo do tempo e controle Samsung equivalente; ampliar reprodução para
formatos/mips/offsets/layouts realmente usados. BC2/BC4/BC5/BC6/BC7, partial
compressed uploads, arrays/mips e fonte da camada instalada continuam
**NOT TESTED** neste probe. Não aplicar wave64/DCC/timeout genérico sem A/B.
