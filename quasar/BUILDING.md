# Quasar — build e validação

Código ativo em `quasar/`; os comandos abaixo relativos ao módulo devem ser
executados a partir dessa pasta. Builds e relatórios datados mantêm seus nomes
históricos em `../archive/radv-xclipse940/build-*` e `../data/devices/`.
O cache Mesa preservado é selecionado por `build-nir-client.ps1 -Dependencies`;
por padrão usa `../archive/radv-xclipse940/deps-nir-20260907`. Não renomear/regravar caches
ou snapshots para atualizar branding. Novos outputs devem usar nomes inéditos.

Da raiz do repositório, build NIR Android atual:

```powershell
./quasar/scripts/build-nir-client.ps1 -MesaBuild archive/radv-xclipse940/deps-nir-20260907/build-android-repro -OutputDirectory quasar/build-nir-android-local-01
```

As seções datadas abaixo são histórico técnico. Status atual: `../PORT_STATUS.md`.

Pipeline restrito: `scripts/build-submit-client.ps1 -Pipeline -OutputDirectory <novo>`.
Build NDK validado: `build-pipeline-20260907-01`; cliente recebe `compact66.spv`,
compila uma vez e testa ownership/reuso e binding inválido.
[Evidências](../data/devices/SM-S926B/2026-09-07-pipeline-01/RESULTS.md).
Para targets Meson de submit/pipeline, também é necessário `sgpu_cp_dir`
apontando ao source Samsung `drivers/gpu/drm/samsung/gpu/sgpu` (soc15d.h).
Meson não foi executado nesta sessão.

Último build testado: `build-shader-reloc-20260907-03`, com opções limitadas
`SGPU_OUTPUT_VA`, `SGPU_DESCRIPTOR_VA` e `SGPU_SYNTH_DESCRIPTOR`.
[Comandos nos JSON, hashes e limites](../data/devices/SM-S926B/2026-09-07-relocation-01/RESULTS.md).

## Shader conhecido — marco posterior de 2026-09-07

`scripts/build-reference.ps1 -OutputDirectory <novo>` gera GLSL/SPIR-V validado,
referência Vulkan Samsung e capturador de ioctls restrito ao próprio processo.
`scripts/build-shader.ps1 -OutputDirectory <novo>` gera submit independente
`sgpu-shader-probe`, usando os snapshots capturados como entradas offline.
Ambos recusam diretórios existentes. O build shader02 passou com e sem dispatch.
[Procedimento, hashes, limitações e comandos](../data/devices/SM-S926B/2026-09-07-shader-01/RESULTS.md).

## API de recursos/submit — marco posterior

`scripts/build-shader.ps1 -OutputDirectory <novo>` agora também compila
`src/sgpu_submit.c` e liga o probe à API `sgpu_submit_run()`. Para testar a
propriedade de reuso no mesmo processo, use:

```powershell
.\scripts\build-submit-client.ps1 -OutputDirectory .\build-submit-client-NOVO
```

O cliente executa `prepare`, dois submits add66 e um controle sem dispatch,
reutilizando o mesmo programa em memória. No S926B, o build
`build-submit-client-20260907-01` passou os quatro retornos, com fence/readback
nos submits e `fd_closed=1` em cada chamada. O protocolo completo, comandos,
VAs, BO list, chunks, estado de contexto, faults e hashes está em
[2026-09-07-submit-api-01](../data/devices/SM-S926B/2026-09-07-submit-api-01/RESULTS.md).
Uma repetição posterior passou um descritor de 64 KiB fornecido pelo chamador,
sem metadata separada; [logs instrumentados](../data/devices/SM-S926B/2026-09-07-descriptor-api-02/RESULTS.md).
O build direto NDK é o caminho validado nesta máquina; Meson foi atualizado,
mas não está instalado neste ambiente.

## Literal completo confirmado

O build `build-shader-literal12345678-20260907-01` aceita a forma observada do
literal `0x12345678`; o build posterior do parser executa também o SPIR-V dessa
constante. O template offline reproduz o BO capturado byte a byte e os submits
comprovados estão em [literal-01](../data/devices/SM-S926B/2026-09-07-literal12345678-01/RESULTS.md),
[literal-03](../data/devices/SM-S926B/2026-09-07-literal12345678-03/RESULTS.md) e
[template-06](../data/devices/SM-S926B/2026-09-07-literal12345678-06/RESULTS.md).
Constantes entre 3 e 63 e outras operações continuam rejeitadas por falta de
captura; isso não é uma afirmação de ISA AMD geral.

Os auditores direcionados de evidência (`test_cs_evidence.py`,
`test_shader_evidence.py` e `test_relocation_evidence.py`) passaram. O
`unittest discover` amplo não é o comando de validação deste estado: inclui um
teste host que espera o DLL como argumento e uma auditoria histórica que ainda
aponta para o caminho antigo do binário. Esses dois itens permanecem manutenção
de compatibilidade, não falhas do experimento no aparelho.

## CS validado em 2026-09-07

Novo build isolado (recusa diretório existente para preservar experimentos):

```powershell
.\scripts\build-cs.ps1 -OutputDirectory .\build-cs-NOVO
```

Usa o source Samsung reorganizado em `../vendor/SM-S926B-opensource/SM-S926B_16_Opensource/Kernel/kernel`.
O binário `sgpu-cs-probe --prepare` não submete; `--submit [valor-u32]` executa
WRITE_DATA, espera fence por até 2 s e verifica readback/guardas. Use ADB serial
explícito, diretório remoto novo, `timeout 15` e `capture-adb.ps1` com labels novos.
Build `build-cs-20260907-02` passou quatro submits no S926B; **não** usar 01 como
baseline: ele provocou fault por falta de X no IB.
[Logs e contrato exato](../data/devices/SM-S926B/2026-09-07-cs-01/RESULTS.md).

O build antigo abaixo precisa de `-SgpuUapi` apontando para o subdiretório
`include/uapi/drm` desse kernel após a reorganização das pastas.

## Probes anteriores

O build Windows usa NDK r27 (`27.0.12077973`), Clang 18, Android API 34 e AArch64.
O script usa o NDK instalado em `%LOCALAPPDATA%/Android/Sdk/ndk/27.0.12077973`.
Os headers Samsung vêm da pasta irmã `SM-S926B`. Ambos os caminhos podem ser
sobrescritos por `-Ndk` e `-SgpuUapi`. Não é necessário Meson para esse build.

Na pasta `radv-xclipse940`, em PowerShell:

```powershell
.\scripts\build-android.ps1 -Analyze
.\scripts\test-host.ps1 -Python python
```

`-Python` aceita o caminho de qualquer Python 3; os testes usam apenas a biblioteca
padrão. O teste host compila as funções C portáveis de perfil e cálculo de VA como
DLL Windows sem CRT, usando Clang/LLD do NDK, e as executa por ctypes. Seu pequeno
header de errno fica restrito ao build host; Android usa os headers do NDK.

Saídas em `build-android/`:

- `sgpu-memory-probe`: consulta DRM, memória GTT/CPU/VA ou importação PRIME direta.
- `sgpu-import-probe`: importação via libdrm corrigida; não faz VA/CS.
- `sgpu-sync-probe`: contexto e syncobjs/sync_file sinalizados pela CPU; não faz CS.
- `build-manifest.json`: agora registra cinco executáveis quando o sync probe está incluído.
- `xclipse-sgpu-probe`: descoberta de símbolos e diagnóstico do loader.
- `xclipse-profile-test`: teste C do perfil, para executar no Android.
- `build-manifest.json`: hashes dos artefatos, fontes, headers UAPI e versão NDK.

Compilação usa `-Wall -Wextra -Werror`; `-Analyze` também roda o analisador estático
Clang. Os executáveis PIE usam alinhamento de segmentos de 16 KiB. Compilar e
analisar não equivalem a executar ioctls no telefone.

O teste host verifica intervalos/overflow de VA (incluindo 2.000 casos aleatórios
com semente fixa), separação de IDs e correspondência com o JSON Vulkan. A auditoria
ELF verifica o defeito do binário antigo. Nenhum deles testa uma GPU.

## Execução no aparelho

Na validação local de 2026-09-06, `adb devices -l` não listou aparelhos.
Posteriormente o SM-S926B foi conectado e [os testes passaram](../data/devices/SM-S926B/2026-09-06-bringup/RESULTS.md)
como usuário ADB shell, sem root. Use o processo/UID que
tenha acesso ao render node e ao heap. Não é necessário alterar SELinux, bibliotecas
de sistema ou configuração do Eden para estes testes.

```powershell
adb shell mkdir -p /data/local/tmp/radv-bringup
adb push build-android/. /data/local/tmp/radv-bringup/
adb shell chmod 755 /data/local/tmp/radv-bringup/sgpu-memory-probe /data/local/tmp/radv-bringup/sgpu-import-probe /data/local/tmp/radv-bringup/xclipse-profile-test
adb shell /data/local/tmp/radv-bringup/xclipse-profile-test
```

Exemplos em shell do aparelho com permissões adequadas, salvando cada execução:

```sh
cd /data/local/tmp/radv-bringup
timeout 20 ./sgpu-memory-probe > query.txt 2>&1
echo $?
timeout 20 ./sgpu-memory-probe --memory > native-memory.txt 2>&1
echo $?
timeout 20 ./sgpu-memory-probe --heap /dev/dma_heap/system-uncached > prime-import.txt 2>&1
echo $?
timeout 20 ./sgpu-import-probe --heap /dev/dma_heap/system-uncached > vendor-import.txt 2>&1
echo $?
timeout 20 ./sgpu-import-probe --size 4096 > vendor-import-4k.txt 2>&1
echo $?
timeout 20 ./sgpu-memory-probe --heap /dev/dma_heap/system-uncached --map-import > imported-va.txt 2>&1
echo $?
timeout 20 ./sgpu-sync-probe > context-sync-file.txt 2>&1
echo $?
```

Os probes não contêm timeout interno; o wrapper limita o processo, mas não garante
interromper uma syscall presa no kernel. Nenhum teste submete comandos GPU.

Se `dlopen` falhar por namespace, o teste PRIME direto continua disponível. Não
interprete essa falha como rejeição do DMA-BUF pelo SGPU. Para comparar resultados,
guarde o hash da biblioteca efetivamente carregada, versão de kernel e os logs.

| Resultado | Interpretação |
| --- | --- |
| Memória nativa passa | Alocação/CPU/map/unmap passaram no novo probe; GPU não testada |
| PRIME direto falha | O log identifica request e errno para investigar kernel/exporter |
| PRIME passa, vendor falha | Investigar namespace/ABI/libdrm e etapas posteriores, inclusive lseek |
| Vendor passa | Importação corrigida demonstrada; ainda falta VA/CS/fence/compute |

## Frontend NIR experimental (2026-09-08)

O frontend antigo continua independente. `scripts/build-mesa-nir.ps1` compila
Mesa 24.3.4 sem drivers; `scripts/build-nir-client.ps1` linka o frontend/lowering
novo ao emitter/API existentes. Há builds Windows compile-only e Android com
submit opt-in. Use diretórios novos. Dependências, hashes, comandos exatos e
resultados no S926B estão no [relatório NIR](../data/devices/SM-S926B/2026-09-08-nir-gpu-01/RESULTS.md).

## Meson em Linux/Android

O build básico de descoberta e perfil permanece disponível:

```sh
meson setup build
meson compile -C build
meson test -C build
```

Para habilitar os probes com UAPI Samsung, configure
`-Dsgpu_uapi_dir=/caminho/para/kernel/include/uapi/drm` e, em cross-build, forneça
o cross-file do seu NDK. Não aponte para o `amdgpu_drm.h` desktop. O fluxo Meson
não foi executado nesta máquina; o build Android direto foi compilado e analisado.
