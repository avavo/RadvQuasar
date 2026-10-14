"""Package the private ICD, tested Wrapper and candidate Wine 10 bridge.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT
"""
import hashlib
import json
import shutil
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
REF = Path("C:/Users/usuario/AppData/Local/Temp/quasar-external-refs")
DEST = ROOT / "packages/quasar940-adrenotools/quasar4-winlator-fix"
DEST.mkdir(parents=True, exist_ok=True)
inputs = {
    "vulkan.quasar.so": ROOT / "quasar/build-quasar-hints-20261011/vulkan.quasar.so",
    "winlator/libvulkan_wrapper.so": REF / "build-wrapper-quasar4-20261012/libvulkan_wrapper.so",
    "winlator/winevulkan.dll": REF / "build-wine10-quasar4-20261012/winevulkan.dll",
    "winlator/winevulkan.so": REF / "build-wine10-quasar4-20261012/winevulkan.so",
}
checks = {}
for name, source in inputs.items():
    target = DEST / name
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, target)
    checks[name] = {"sha256": hashlib.sha256(target.read_bytes()).hexdigest(), "bytes": target.stat().st_size}
meta = json.loads((ROOT / "packages/quasar940-adrenotools/quasar4-experimental/meta.json").read_text())
meta.update(name="Quasar 4 extensions fixed", packageVersion="Quasar-v0.2.6-quasar4-fixed", description="Xclipse 940, private QUASAR ABI v1. Requires corrected Wrapper and Wine bridge in Winlator. Separate integration package; this driver ZIP contains only meta.json and vulkan.quasar.so.")
(DEST / "meta.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
readme = '''# Quasar 4: correção da ponte Winlator

Pacote experimental para Xclipse 940, Android arm64/API 34 e Winlator
7.1.4x-cmod (com.winlator.vanilla), Wine 10-arm64ec-0.

Inclui as quatro extensões privadas:
- VK_QUASAR_performance_hints
- VK_QUASAR_execution_hints
- VK_QUASAR_frame_control
- VK_QUASAR_performance_telemetry

O driver já implementava as quatro. Esta revisão acrescenta o suporte ao
Wrapper (enumeração, features e funções) e a ponte Wine gerada com seus
conversores de handles/pNext e dez funções privadas. O Wrapper também preserva
a rejeição de features inválidas, sem recriar o device descartando o pedido.

## Instalar

1. Importe Quasar-v0.2.6-quasar4-AdrenoTools.zip no gerenciador AdrenoTools do
   Winlator. Esse ZIP contém somente meta.json e vulkan.quasar.so na raiz.
2. Extraia Quasar4-Winlator-integration.zip no computador. Feche o contêiner/jogos, conecte o celular por
   USB com depuração autorizada e execute INSTALAR-WINLATOR.ps1 pelo PowerShell.
   O script altera o Wrapper e a ponte Wine do alvo acima, conferindo os hashes
   originais e criando backup antes de alterar qualquer arquivo.
3. Abra novamente o contêiner e confira as extensões de DEVICE no VulkanCapsViewer.

Somente importar o ZIP como driver NÃO atualiza o Wrapper nem o Wine.
O instalador recusa versões com binários diferentes; não é um pacote universal.
O Wrapper experimental ativa o gate do ICD no processo, respeitando um valor
explícito RADV_QUASAR_EXPERIMENTAL_EXTENSIONS=0.

## Reverter

O instalador mostra a pasta de backup no celular. Execute:
adb shell run-as com.winlator.vanilla sh PASTA_DO_BACKUP/restaurar.sh
Feche o contêiner antes de reverter e selecione novamente o driver anterior.

## O que foi validado

ICD e Wrapper no SM-S926B: as quatro anunciadas, features, dez chamadas,
lifecycle/gating, ADPF e GPU fill/readback passaram; zero erros de dados e
guardas, contadores de falha GPU estáveis. O Wrapper deste ZIP é exatamente
o binário testado (SHA256 em artifact.json).

Wine: enumeração e dez chamadas privadas passaram em programa Windows ARM64EC
dentro do Winlator. Na mesma configuração controlada, a lista anterior de 197
extensões permaneceu inteira e passou a 201, acrescentando somente as quatro.
A contagem total no VulkanCapsViewer pode variar com driver, layers e contêiner.
O módulo Vulkan usa o fonte Proton 10 compatível com a interface win32u v35,
preservando os recursos de interop e os dois nomes auxiliares Wine de VR.
A DLL PE e o módulo Unix precisam ser atualizados juntos. A configuração de
teste desativa layers/BCn; os jogos e o desempenho não foram medidos.

ABI privada v1, sem registro Khronos/CTS. Não há ganho de FPS garantido,
controle direto de frequência ou integração automática do Eden. Um emulador
precisa integrar as chamadas. Limites térmicos e políticas do Android prevalecem.

## Fontes e licenças

Fontes alterados e scripts estão em source/. Wine: LGPL-2.1-ou-posterior;
COPYING.WINE.LIB acompanha o pacote. Base Wine 10.0:
https://github.com/wine-mirror/wine/tree/wine-10.0
Módulo Vulkan Proton 10:
https://github.com/ValveSoftware/wine/tree/3e255b997c306b83745193775bc8e1ef96a00ca7/dlls/winevulkan
Wrapper: commit b8663654f7eacad900d2a23958422c64878fdf79:
https://github.com/leegao/gamenative-wrapper/tree/b8663654f7eacad900d2a23958422c64878fdf79
Os fontes/patches do ICD e suas licenças estão incluídos em source/driver/.
Não foram incluídas bibliotecas privadas do Android, APK ou bibliotecas de
terceiros extraídas do celular. A compilação usa as dependências do alvo.
'''
(DEST / "LEIA-ME.md").write_text(readme, encoding="utf-8")
install_sh = '''#!/system/bin/sh
set -eu
cd "$(dirname "$0")"
base=/data/user/0/com.winlator.vanilla
if ps -A -o NAME | grep -Eiq '(^|[ /])(wine|wineserver|eden|yuzu|citron|re2([.]exe)?|Cuphead([.]exe)?|gta_sa|GTAIV|GTA5|RDR2)($|[ /.])'; then echo 'Feche os jogos e o conteiner.' >&2; exit 2; fi
backup="$base/cache/quasar4-backup-$(date +%Y%m%d-%H%M%S)"
[ ! -e "$backup" ] || exit 2
mkdir "$backup"
manifest="$backup/targets.txt"
printf '%s|%s|%s\n' "$base/files/imagefs/usr/lib/libvulkan_wrapper.so" '7610e1e40ced9e5359b11a8cee444280d551fc7b3fe4dfda1ef6ca98cd864b07' 'winlator/libvulkan_wrapper.so' > "$manifest"
printf '%s|%s|%s\n' "$base/files/contents/Wine/10-arm64ec-0/lib/wine/aarch64-windows/winevulkan.dll" '3f7c62934636865b8a06b95f95b8e10bcf1d94cc800d04e6458ff1a2fee8d3b1' 'winlator/winevulkan.dll' >> "$manifest"
printf '%s|%s|%s\n' "$base/files/contents/Wine/10-arm64ec-0/lib/wine/aarch64-unix/winevulkan.so" '288e1213b0093142d1ef4312608e24f763c0cc791fabADF532f13325b8b5b2f0' 'winlator/winevulkan.so' | tr A-F a-f >> "$manifest"
for id in 1 2; do
    dll="$base/files/imagefs/home/xuser-$id/.wine/drive_c/windows/system32/winevulkan.dll"
    if [ -f "$dll" ]; then printf '%s|%s|%s\n' "$dll" '3f7c62934636865b8a06b95f95b8e10bcf1d94cc800d04e6458ff1a2fee8d3b1' 'winlator/winevulkan.dll' >> "$manifest"; fi
done
# Validate every destination and source before modifying any installed file.
while IFS='|' read -r target expected source; do
    [ -f "$target" ] || exit 2
    actual=$(sha256sum "$target" | cut -d' ' -f1)
    if [ "$actual" != "$expected" ]; then echo "Versao diferente: $target. Nenhum arquivo instalado foi alterado." >&2; exit 2; fi
done < "$manifest"
sha256sum -c winlator/SHA256SUMS || exit 2
printf '#!/system/bin/sh\nset -eu\ncd "$(dirname "$0")"\n' > "$backup/restaurar.sh"
index=0
while IFS='|' read -r target expected source; do
    cp -p "$target" "$backup/$index.original"
    printf "cp -p '%s.original' '%s.quasar4-restore'\nmv '%s.quasar4-restore' '%s'\n" "$index" "$target" "$target" "$target" >> "$backup/restaurar.sh"
    index=$((index + 1))
done < "$manifest"
chmod 700 "$backup/restaurar.sh"
while IFS='|' read -r target expected source; do
    cp "$source" "$target.quasar4-new"
    chmod 755 "$target.quasar4-new"
    mv "$target.quasar4-new" "$target"
done < "$manifest"
echo "Instalado. Backup: $backup"
echo 'Ponte Wine experimental: confira no VulkanCapsViewer antes de usar em jogos.'
'''
(DEST / "instalar.sh").write_text(install_sh, encoding="utf-8", newline="\n")
ps = '''param([string]$AdbPath = "C:/Users/usuario/Downloads/platform-tools/adb.exe")
$ErrorActionPreference = 'Stop'
if (!(Test-Path -LiteralPath $AdbPath)) { $AdbPath = (Get-Command adb.exe -ErrorAction Stop).Source }
function Invoke-QuasarAdb { & $AdbPath @args; if ($LASTEXITCODE -ne 0) { throw 'Falha no ADB; veja a mensagem acima.' } }
Invoke-QuasarAdb get-state
$QuasarStage = 'cache/quasar4-installer-20261012'
Invoke-QuasarAdb shell run-as com.winlator.vanilla mkdir -p "$QuasarStage/winlator"
Invoke-QuasarAdb push "$PSScriptRoot/instalar.sh" /data/local/tmp/quasar4-instalar.sh
Invoke-QuasarAdb shell run-as com.winlator.vanilla cp /data/local/tmp/quasar4-instalar.sh "$QuasarStage/instalar.sh"
foreach ($QuasarName in @('libvulkan_wrapper.so','winevulkan.dll','winevulkan.so','SHA256SUMS')) {
    Invoke-QuasarAdb push "$PSScriptRoot/winlator/$QuasarName" "/data/local/tmp/quasar4-$QuasarName"
    Invoke-QuasarAdb shell run-as com.winlator.vanilla cp "/data/local/tmp/quasar4-$QuasarName" "$QuasarStage/winlator/$QuasarName"
}
Invoke-QuasarAdb shell run-as com.winlator.vanilla sh "$QuasarStage/instalar.sh"
'''
(DEST / "INSTALAR-WINLATOR.ps1").write_text(ps, encoding="utf-8-sig")
(DEST / "winlator/SHA256SUMS").write_text("".join(v["sha256"] + "  " + k + "\n" for k, v in checks.items() if k.startswith("winlator/")), encoding="ascii", newline="\n")
source = DEST / "source"
source.mkdir(exist_ok=True)
for folder in ("extensions", "wrapper-integration/quasar4", "wine-integration/quasar4", "radv-integration/magellan-quasar-hints"):
    shutil.copytree(ROOT / "quasar" / folder, source / ("driver" if folder.startswith("radv") else folder), dirs_exist_ok=True)
for script in ("prepare-quasar-wrapper.py", "build-quasar-wrapper.py", "wrapper-shim-pkgconfig.py", "prepare-quasar-wine.py", "build-quasar-wine.py", "build-quasar-windows-probe.py", "package-quasar4-winlator.py"):
    (source / "scripts").mkdir(exist_ok=True)
    shutil.copyfile(ROOT / "quasar/scripts" / script, source / "scripts" / script)
for file in ("include/wine/vulkan.h", "include/wine/vulkan_driver.h", "include/winnt.h", "dlls/winevulkan/vulkan.c", "dlls/winevulkan/vulkan_private.h", "dlls/winevulkan/loader.c", "dlls/winevulkan/vulkan_loader.h", "dlls/winevulkan/make_vulkan", "dlls/winevulkan/vk_custom.xml", "dlls/winevulkan/vulkan_thunks.c", "dlls/winevulkan/vulkan_thunks.h", "dlls/winevulkan/loader_thunks.c", "dlls/winevulkan/loader_thunks.h", "dlls/winevulkan/winevulkan.spec"):
    target = source / "wine-modified" / file
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(REF / "wine10-quasar4-20261012-src" / file, target)
shutil.copyfile(REF / "wine10-quasar4-20261012-src/COPYING.LIB", DEST / "COPYING.WINE.LIB")
manifest = {"package": meta["packageVersion"], "private_abi": 1, "files": checks,
            "validation": {"icd": "PASS Android SM-S926B", "wrapper": "PASS absent/api/gpu through Android Vulkan loader; counters stable", "wine": "PASS Windows ARM64EC within Winlator: discovery 197 -> 201, existing list preserved, four QUASAR names and ten private commands; CPU/API validation without GPU command buffers"},
            "installed_by_packager": False}
(DEST / "artifact.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
package = DEST / "Quasar4-Winlator-integration.zip"
with zipfile.ZipFile(package, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    for file in sorted(DEST.rglob("*")):
        if file.is_file() and file.suffix != ".zip":
            z.write(file, file.relative_to(DEST).as_posix())
with zipfile.ZipFile(package) as z:
    assert z.testzip() is None
    for name, v in checks.items():
        assert hashlib.sha256(z.read(name)).hexdigest() == v["sha256"]
print(str(package), package.stat().st_size, hashlib.sha256(package.read_bytes()).hexdigest())
driver_zip = DEST / "Quasar-v0.2.6-quasar4-AdrenoTools.zip"
with zipfile.ZipFile(driver_zip, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    for name in ("meta.json", "vulkan.quasar.so"):
        z.write(DEST / name, name)
with zipfile.ZipFile(driver_zip) as z:
    assert sorted(z.namelist()) == ["meta.json", "vulkan.quasar.so"]
    assert hashlib.sha256(z.read("vulkan.quasar.so")).hexdigest() == checks["vulkan.quasar.so"]["sha256"]
    assert z.testzip() is None
print("adrenotools_format=PASS", str(driver_zip), driver_zip.stat().st_size)
# Replace the previously supplied mixed archive with the valid driver format.
shutil.copyfile(driver_zip, DEST / "Quasar-v0.2.6-quasar4-Winlator-fix.zip")
