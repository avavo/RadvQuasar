"""Package a build-only Quasar4 + P0-P3 candidate in strict AdrenoTools format.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT
"""
import argparse
import hashlib
import json
import shutil
import struct
import subprocess
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MODULE = ROOT / "quasar"
PROFILE = MODULE / "radv-integration/magellan-quasar4-compat"
EXTENSIONS = (
    "VK_QUASAR_performance_hints", "VK_QUASAR_execution_hints",
    "VK_QUASAR_frame_control", "VK_QUASAR_performance_telemetry",
)
COMMANDS = (
    "CreatePerformanceSessionQUASAR", "DestroyPerformanceSessionQUASAR",
    "SetPerformanceHintQUASAR", "QueueSetPerfHintQUASAR",
    "QueueSetExecutionHintQUASAR", "SetFrameTargetQUASAR",
    "ReportFrameWorkQUASAR", "CancelFrameQUASAR",
    "GetFramePacingAdviceQUASAR", "GetPerformanceTelemetryQUASAR",
)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def archive(path, files):
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, data in files:
            entry = zipfile.ZipInfo(name, date_time=(2026, 10, 12, 0, 0, 0))
            entry.compress_type = zipfile.ZIP_DEFLATED
            entry.external_attr = 0o644 << 16
            z.writestr(entry, data)
    with zipfile.ZipFile(path) as z:
        if z.testzip() is not None:
            raise ValueError("Archive CRC failed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("source", type=Path)
    parser.add_argument("--ndk", type=Path, default=Path("C:/Users/usuario/android-ndk-r29"))
    parser.add_argument("--zig", type=Path, default=Path("C:/Users/usuario/tools/zigx/zig-x86_64-windows-0.15.2/zig.exe"))
    args = parser.parse_args()
    source, build = args.source.resolve(), args.build.resolve()
    profile = json.loads((PROFILE / "profile.json").read_text(encoding="utf-8"))
    if profile["status"] != "PASS":
        raise ValueError("Missing combined source replay")
    for name, expected in profile["files_lf_sha256"].items():
        actual = hashlib.sha256((source / name).read_bytes().replace(b"\r\n", b"\n")).hexdigest()
        if actual != expected:
            raise ValueError(f"Source changed after replay: {name}")
    build_info = json.loads((build / "meson-info/meson-info.json").read_text())
    if Path(build_info["directories"]["source"]).resolve() != source:
        raise ValueError("Build uses a different source tree")
    out = ROOT / "packages/quasar940-adrenotools/quasar4-compat-20261012"
    out.mkdir(parents=True, exist_ok=True)
    diagnostic = MODULE / "build-quasar4-compat-20261012"
    diagnostic.mkdir(parents=True, exist_ok=True)
    toolchain = args.ndk / "toolchains/llvm/prebuilt/windows-x86_64/bin"
    library = out / "vulkan.quasar.so"
    subprocess.run([str(toolchain / "llvm-strip.exe"), "--strip-unneeded", "-o", str(library),
                    str(build / "src/amd/vulkan/libvulkan_radeon.so")], check=True)
    data = library.read_bytes()
    if data[:6] != b"\x7fELF\x02\x01" or struct.unpack_from("<HH", data, 16) != (3, 183):
        raise ValueError("Expected a little-endian AArch64 ELF shared library")
    for name in EXTENSIONS + tuple("vk" + command for command in COMMANDS):
        if name.encode() + b"\0" not in data:
            raise ValueError(f"Missing private discovery/dispatch string: {name}")
    symbols = subprocess.check_output([str(toolchain / "llvm-readelf.exe"), "--dyn-syms", str(library)], text=True)
    for name in ("vk_icdGetInstanceProcAddr", "vk_icdNegotiateLoaderICDInterfaceVersion", "vk_icdGetPhysicalDeviceProcAddr"):
        if name not in symbols:
            raise ValueError(f"Missing ICD entrypoint: {name}")
    dynamic = subprocess.check_output([str(toolchain / "llvm-readelf.exe"), "-d", str(library)], text=True)
    (diagnostic / "elf-dynamic.txt").write_text(dynamic, encoding="utf-8")

    # Execute the actual gate extracted from the driver, with mocked Android
    # properties. This is a host test of discovery, not an Android GPU test.
    pdev = (source / "src/amd/vulkan/radv_physical_device.c").read_text(encoding="utf-8")
    start = pdev.index("static bool\nradv_quasar_extensions_enabled(")
    end = pdev.index("\nstatic void\nradv_physical_device_get_supported_extensions", start)
    gate = '''#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define __ANDROID__ 1
#define PROP_VALUE_MAX 92
#define AC_XCLIPSE_940 940
struct radv_physical_device { struct { int xclipse_model; } info; };
static const char *property_value;
static int __system_property_get(const char *key, char *value) {
   assert(!strcmp(key, "debug.radv_quasar_extensions"));
   if (!property_value) return 0;
   strcpy(value, property_value); return (int)strlen(value);
}
''' + pdev[start:end] + '''
int main(void) {
   struct radv_physical_device device = {{940}};
   _putenv_s("RADV_QUASAR_EXPERIMENTAL_EXTENSIONS", "");
   assert(radv_quasar_extensions_enabled(&device));
   device.info.xclipse_model = 920; assert(!radv_quasar_extensions_enabled(&device));
   device.info.xclipse_model = 950; assert(!radv_quasar_extensions_enabled(&device));
   device.info.xclipse_model = 940;
   _putenv_s("RADV_QUASAR_EXPERIMENTAL_EXTENSIONS", "0"); assert(!radv_quasar_extensions_enabled(&device));
   _putenv_s("RADV_QUASAR_EXPERIMENTAL_EXTENSIONS", "1"); assert(radv_quasar_extensions_enabled(&device));
   _putenv_s("RADV_QUASAR_EXPERIMENTAL_EXTENSIONS", "invalid"); assert(!radv_quasar_extensions_enabled(&device));
   _putenv_s("RADV_QUASAR_EXPERIMENTAL_EXTENSIONS", "");
   property_value = "0"; assert(!radv_quasar_extensions_enabled(&device));
   property_value = "1"; assert(radv_quasar_extensions_enabled(&device));
   property_value = "invalid"; assert(!radv_quasar_extensions_enabled(&device));
   property_value = "0";
   _putenv_s("RADV_QUASAR_EXPERIMENTAL_EXTENSIONS", "1"); assert(radv_quasar_extensions_enabled(&device));
   property_value = "1";
   _putenv_s("RADV_QUASAR_EXPERIMENTAL_EXTENSIONS", "0"); assert(!radv_quasar_extensions_enabled(&device));
   puts("quasar4_discovery_host=PASS cases=11"); return 0;
}
'''
    gate_source = diagnostic / "discovery-host.c"
    gate_binary = diagnostic / "discovery-host.exe"
    gate_source.write_text(gate, encoding="utf-8", newline="\n")
    subprocess.run([str(args.zig), "cc", "-std=c11", "-O1", str(gate_source), "-o", str(gate_binary)], check=True)
    gate_result = subprocess.check_output([str(gate_binary)], text=True)
    if "quasar4_discovery_host=PASS" not in gate_result:
        raise ValueError("Discovery host test failed")
    (diagnostic / "discovery-host.log").write_text(gate_result, encoding="utf-8")

    meta = {
        "schemaVersion": 1, "name": "Quasar 4 + RGB8 P010 compat",
        "description": "Xclipse 940: four private QUASAR ABI v1 extensions, RGB8 sampled/transfer fallback, selected Samsung P010 AHB layouts, honest 10/12-bit filtering. Combined candidate: build/host checks passed; device retest pending. PVRTC conversion is external.",
        "author": "Quasar contributors", "packageVersion": "Quasar-v0.2.6-quasar4-compat-20261012",
        "vendor": "AMD", "driverVersion": "26.3.0-devel, Vulkan 1.4", "minApi": 34,
        "libraryName": "vulkan.quasar.so",
    }
    (out / "meta.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    driver_zip = out / "Quasar-v0.2.6-quasar4-compat-AdrenoTools.zip"
    archive(driver_zip, [(name, (out / name).read_bytes()) for name in ("meta.json", "vulkan.quasar.so")])
    with zipfile.ZipFile(driver_zip) as z:
        if z.namelist() != ["meta.json", "vulkan.quasar.so"] or hashlib.sha256(z.read("vulkan.quasar.so")).hexdigest() != digest(library):
            raise ValueError("Invalid AdrenoTools layout or binary mismatch")

    readme = '''# Quasar 4 + compatibilidade RGB8/P010

ZIP para importar no AdrenoTools/Winlator: Quasar-v0.2.6-quasar4-compat-AdrenoTools.zip.
Contém somente meta.json e vulkan.quasar.so na raiz. Selecione
**Quasar 4 + RGB8 P010 compat** no contêiner depois da importação.

Preserva as quatro extensões privadas ABI v1. Neste pacote a descoberta fica
ativa por padrão apenas no Xclipse 940, inclusive na consulta direta do menu
do Winlator. Não precisa de setprop para ativar. Um valor explícito 0 em
RADV_QUASAR_EXPERIMENTAL_EXTENSIONS ou debug.radv_quasar_extensions desativa.
A aplicação ainda precisa habilitar as extensões/features e usar suas chamadas.
A ponte Wrapper/Wine corrigida continua necessária para a rota Windows; a
instalação já feita no celular pode ser mantida. Este ZIP não altera essa ponte.

## Correções incorporadas

- RGB8 UNORM usa RGBA8 internamente nos usos validados: imagem 2D optimal,
  uma amostra, sampled/transfer/host copy, sem flags adicionais. Memória custa
  quatro bytes por pixel. Não amplia esse fallback para storage, attachment,
  blit, sRGB, BGR, sparse, mutable ou AHB RGB8. RADV_XCLIPSE_RGB8=0 desativa.
- Alguns AHB Android P010 com acesso CPU e layout Samsung reconhecido podem
  ser importados/amostrados com nearest, conforme os casos anteriores até
  1920x1080. Layouts desconhecidos e P010 GPU-only são recusados. Decoders e
  câmeras reais não foram validados.
- Remove o anúncio de filtragem linear nos formatos R10X6/R12X4 e YCbCr 420
  de dois planos de 10/12 bits afetados pelos erros anteriores. Nearest e
  transfer permanecem nos usos suportados.
- PVRTC permanece externo: Quasar_format_p23_tools_arm64.zip contém a
  ferramenta PVRTC1 -> RGBA e sua licença. O carregador do jogo/emulador deve
  integrá-la. O driver não anuncia PVRTC nem beneficia automaticamente jogos.

## Validação e limites

Os componentes separados já tiveram testes no SM-S926B. Esta combinação
compilou, passou no replay integral dos fontes e no teste host da descoberta
(padrão, overrides e restrição de hardware). O ELF e o ZIP foram conferidos.
**Este binário combinado ainda não foi retestado no celular.** Nenhuma medida
nova de FPS, energia, CTS, jogos ou materiais do RE2 foi realizada.
ABI experimental privada, sem registro Khronos. HIGH/MAX continuam hints;
o driver não força frequência e respeita os mecanismos públicos do Android.

## Fontes

Quasar4-compat-source.zip contém o perfil, patches, SDK privado, fontes Quasar,
scripts e licenças. Base Mesa 26.3.0-devel:
https://gitlab.freedesktop.org/mesa/mesa/-/tree/e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35
Os patches são aplicados na ordem de source/radv-integration/
magellan-quasar4-compat/profile.json. P0/P1 só foi adaptado para evitar a
duplicação de quasar-source-dir no Meson; todos os hunks do driver são iguais.
O perfil MAGELLAN ativo e os ZIPs anteriores não foram substituídos.
'''
    (out / "LEIA-ME.md").write_text(readme, encoding="utf-8")
    tools_origin = ROOT / "packages/quasar940-adrenotools/format-p23-20261012/Quasar_format_p23_tools_arm64.zip"
    if digest(tools_origin) != "bafc3f63a2972deb9addbd205b24845280b69016a256147746abfdb7afa5f3a5":
        raise ValueError("PVRTC tools differ from the previously validated package")
    shutil.copyfile(tools_origin, out / tools_origin.name)
    source_files = [("LEIA-ME.md", readme.encode()), ("source/BASE_MESA_COMMIT.txt", (profile["base"] + "\n").encode())]
    for name in profile["series"]:
        path = (MODULE / "radv-integration/mesa-26.3-devel" / name).resolve()
        source_files.append(("source/" + path.relative_to(MODULE).as_posix(), path.read_bytes()))
    source_files.append(("source/radv-integration/magellan-quasar4-compat/profile.json", (PROFILE / "profile.json").read_bytes()))
    source_files.append(("source/radv-integration/magellan-quasar4-compat/README.md", (PROFILE / "README.md").read_bytes()))
    source_files.append(("source/radv-integration/magellan-quasar-hints/profile.json", (MODULE / "radv-integration/magellan-quasar-hints/profile.json").read_bytes()))
    source_files.append(("source/radv-integration/mesa-26.3-devel/README.md", b"Base Mesa: see BASE_MESA_COMMIT.txt and the combined profile.\n"))
    for directory in ("extensions", "src", "include"):
        for path in sorted((MODULE / directory).rglob("*")):
            if path.is_file() and "__pycache__" not in path.parts:
                source_files.append(("source/" + path.relative_to(MODULE).as_posix(), path.read_bytes()))
    for name in ("prepare-quasar4-compat.py", "package-quasar4-compat.py", "verify-mesa-series.py", "build-radv-android.ps1"):
        path = MODULE / "scripts" / name
        source_files.append(("source/scripts/" + name, path.read_bytes()))
    for path in sorted((source / "licenses").rglob("*")):
        if path.is_file():
            source_files.append(("source/mesa-licenses/" + path.relative_to(source / "licenses").as_posix(), path.read_bytes()))
    source_zip = out / "Quasar4-compat-source.zip"
    archive(source_zip, source_files)
    validation = {
        "status": "BUILD_HOST_CHECKS_PASS_DEVICE_PENDING", "source_replay": "PASS",
        "discovery_host": "PASS", "discovery_host_cases": 11,
        "elf_architecture": "AArch64 ELF64 Android API34", "private_dispatch_strings": 10,
        "adrenotools_zip_layout": "PASS", "gpu_tested": False, "game_tested": False,
        "fps_measured": False, "cts_tested": False, "pvrtc_driver_support": False,
        "driver_sha256": digest(library), "driver_bytes": library.stat().st_size,
        "driver_zip": driver_zip.name, "driver_zip_sha256": digest(driver_zip),
        "source_profile": "quasar/radv-integration/magellan-quasar4-compat/profile.json",
        "source_profile_sha256": digest(PROFILE / "profile.json"),
        "source_zip_sha256": digest(source_zip), "tools_zip_sha256": digest(tools_origin),
        "default_discovery": "Xclipse 940 only, explicit env/property override respected",
        "hardware_limits": "unchanged: no direct frequency control",
    }
    (out / "artifact.json").write_text(json.dumps(validation, indent=2) + "\n", encoding="utf-8")
    (diagnostic / "validation.json").write_text(json.dumps(validation, indent=2) + "\n", encoding="utf-8")
    print(gate_result.strip())
    print(f"quasar4_compat_package=PASS zip={driver_zip} sha256={digest(driver_zip)}")
    print("device_retest=PENDING fps_measured=false")


if __name__ == "__main__":
    main()
