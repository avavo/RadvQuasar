# 0018 — preservar a janela GPU 32-bit em imports FD no Xclipse 940

Aplicar **depois de 0001–0017**, sobre Mesa `26.3.0-devel`
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`:

```sh
git apply <series>/gta-import-va32-20261001/0018-import-va32.patch
```

PROVEN no SM-S926B, Android 16, sem root: heap descriptor OPAQUE_FD com
tipo 2/mask 0x4 tinha VA original `0xffff800000200000`, importada
`0xffff800100200000` no 0017. O winsys de import ignorava o requisito
`RADEON_FLAG_32BIT`. Agora importa em `0xffff800000600000`, high32 correto,
e executa compute com descriptors em 0, 4096 e 4194272: wrong=0/guards=0.
O reprodutor antigo rejeita a VA antes de submeter; nenhum hang forçado.

O flag é derivado do memoryType e propagado somente para imports FD no
940; AHB/default ficam em 0. High32 errado devolve erro com cleanup.
Nenhum novo encoding, PTE/cache policy, PM4, feature mask ou wave64 global.
0016/RMILAYOUT e 0017/p71e preservados. Outros modelos não testados.

Reprodutor e runners no repositório:

```powershell
./quasar/scripts/build-descriptor-buffer-probe.ps1 -MesaSource <mesa> -Output <fresh-probe-dir>
python ./quasar/scripts/verify-mesa-series.py <mesa> <fresh-replay.json>
```

Copiar probe, três SPVs e `run-descriptor-buffer-device.sh` para diretório
novo em `/data/local/tmp`; copiar o ICD. **Não executar com jogo aberto**:

```sh
MESA_SHADER_CACHE_DISABLE=true sh run-descriptor-buffer-device.sh ./vulkan.quasar.so unique-label
```

Cada caso tem timeout, logs e exit; o runner não sobrescreve a label.
Regressão adicional usa `run-0018-regression-device.sh`: requer os helpers
AHB/memory-audit/opaque de `build-p71f-probes.ps1`, `gfx/vktri` e shaders,
`l1/vkscenes` e shaders; o caminho baseline 0017 do runner é específico da
sessão e precisa ser ajustado/copiar em outra máquina. Rodar ABI/P6 com
os scripts existentes e P7.2 padrão/wave64, sempre sequencialmente.
Depois de coletar os outputs, verificação completa:

```sh
python quasar/scripts/verify-0018-regression.py <build-root> <0017-opaque-failure.log> <output.json>
```

Resultado: descriptor 13 PASS/1 SKIP, 0017 × 0018 220/220, stock × 0018
210/220, AHB 14/14, triângulo 10/10 por ICD, ABI 9/3/0, P6 35/2/0.
P7.2 continua 3/9 padrão, 7/9 wave64, sem regressão nem resolução de TF.
Replay da série: 18 patches/100 arquivos iguais ao build.

**Não é fix de GTA comprovado:** o usuário testou 0018 no GameNative e
houve device loss com descriptorBuffer=1 e com =0. Auto × opaque foi
coletado depois: opaque/off também FAIL. [Evidência completa](../../../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md).
[Pacote](../../../../packages/quasar940-adrenotools/0018/README.md).
O [addon diag1 separado](../gta-diag1-20261001/README.md) registra a primeira
falha; não altera o 0018 nem seus resultados GPU anteriores.
