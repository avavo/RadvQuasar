"""Package the GPU-tested throughput candidate in strict AdrenoTools format.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT
"""
import argparse
import hashlib
import importlib.util
import json
import shutil
import struct
import subprocess
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MODULE = ROOT / "quasar"
PROFILE = MODULE / "radv-integration/magellan-quasar4-throughput"
OUT = ROOT / "packages/quasar940-adrenotools/quasar4-throughput-20261012"
EVIDENCE = ROOT / "data/devices/SM-S926B/2026-10-12-gpu-throughput/validation.json"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    global PROFILE, OUT, EVIDENCE
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("source", type=Path)
    parser.add_argument("--revision", type=int, choices=(1, 2, 3, 4), default=1)
    args = parser.parse_args()
    revision = "" if args.revision == 1 else str(args.revision)
    if args.revision >= 2:
        PROFILE = MODULE / f"radv-integration/magellan-quasar4-throughput{revision}"
        OUT = ROOT / f"packages/quasar940-adrenotools/quasar4-throughput{revision}-20261012"
        evidence_dir = {2: "2026-10-12-shader-throughput", 3: "2026-10-12-adpf-loader", 4: "2026-10-12-throughput4"}[args.revision]
        EVIDENCE = ROOT / "data/devices/SM-S926B" / evidence_dir / "validation.json"
    build, source = args.build.resolve(), args.source.resolve()
    profile = json.loads((PROFILE / "profile.json").read_text(encoding="utf-8"))
    evidence = json.loads(EVIDENCE.read_text(encoding="utf-8"))
    if args.revision == 2:
        shader_evidence = json.loads((EVIDENCE.parent / "shader-comparison.json").read_text(encoding="utf-8"))
        if shader_evidence["status"] != "FINAL2_SHADER_READBACK_PASS" or shader_evidence["driver_sha256"] != evidence["driver_sha256"]:
            raise ValueError("Final2 shader comparison missing or different binary")
    expected_status = {1: "GPU_PROBES_PASS_GAME_PENDING", 2: "GPU_CORE_PASS_BC_LOSSY_FAILURES_GAME_PENDING", 3: "RUNTIME_ADPF_PASS_GAME_PENDING", 4: "GPU_TARGETED_PASS_RUNTIME_PASS_GAME_PENDING"}[args.revision]
    if profile["status"] != "PASS" or evidence["status"] != expected_status:
        raise ValueError("Missing source replay or final binary GPU tests")
    for name, expected in profile["files_lf_sha256"].items():
        actual = hashlib.sha256((source / name).read_bytes().replace(b"\r\n", b"\n")).hexdigest()
        if actual != expected:
            raise ValueError(f"Source changed after replay: {name}")
    build_info = json.loads((build / "meson-info/meson-info.json").read_text())
    if Path(build_info["directories"]["source"]).resolve() != source:
        raise ValueError("Different source directory")
    if args.revision >= 3:
        options = json.loads((build / "meson-info/intro-buildoptions.json").read_text())
        cache_id = next(o["value"] for o in options if o["name"] == "radv-build-id")
        if cache_id != profile["radv_build_id_override"] or evidence["cache_uuid_parent"] != evidence["cache_uuid_candidate"]:
            raise ValueError("Unverified cache identity compatibility")
        if args.revision == 3 and (evidence["shader_gpu_inputs_vs_parent"] != "identical" or evidence["quasar_sdk_inputs_vs_parent"] != "identical"):
            raise ValueError("Runtime-only scope changed GPU inputs")
        if args.revision == 4 and (evidence["shader_inputs_vs_parent"] != "identical" or evidence["quasar_sdk_inputs_vs_parent"] != "identical" or not evidence["gpu_tested"] or not evidence["runtime_tested"]):
            raise ValueError("Unverified CPU guard scope or runtime/GPU validation")
    spec = importlib.util.spec_from_file_location("compat", MODULE / "scripts/package-quasar4-compat.py")
    compat = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(compat)
    OUT.mkdir(parents=True, exist_ok=True)
    toolchain = Path("C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin")
    library = OUT / "vulkan.quasar.so"
    subprocess.run([str(toolchain / "llvm-strip.exe"), "--strip-unneeded", "-o", str(library),
        str(build / "src/amd/vulkan/libvulkan_radeon.so")], check=True)
    if sha(library) != evidence["driver_sha256"]:
        raise ValueError("Final package differs from the GPU-tested binary")
    data = library.read_bytes()
    if data[:6] != b"\x7fELF\x02\x01" or struct.unpack_from("<HH", data, 16) != (3, 183):
        raise ValueError("Not an AArch64 ELF64 shared library")
    for name in compat.EXTENSIONS + tuple("vk" + c for c in compat.COMMANDS):
        if name.encode() + b"\0" not in data:
            raise ValueError(f"Missing private ABI discovery string: {name}")
    symbols = subprocess.check_output([str(toolchain / "llvm-readelf.exe"), "--dyn-syms", str(library)], text=True)
    for name in ("vk_icdGetInstanceProcAddr", "vk_icdNegotiateLoaderICDInterfaceVersion", "vk_icdGetPhysicalDeviceProcAddr"):
        if name not in symbols:
            raise ValueError(f"Missing ICD entrypoint: {name}")
    meta = {"schemaVersion": 1, "name": "Quasar 4 Throughput" + (" " + revision if revision else ""),
        "description": "Xclipse 940 performance candidate: boundary drain and meta-only extra CB flushes. Four private QUASAR ABI v1 extensions plus RGB8/P010 compatibility. GPU probes passed on SM-S926B; game FPS not measured.",
        "author": "Quasar contributors", "packageVersion": f"Quasar-v0.2.6-quasar4-throughput{revision}-20261012",
        "vendor": "AMD", "driverVersion": "26.3.0-devel, Vulkan 1.4", "minApi": 34, "libraryName": "vulkan.quasar.so"}
    (OUT / "meta.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    if args.revision == 2:
        meta["description"] = "Xclipse 940: throughput1 plus ACO ALU delay hints and a new cache policy. Core GPU probes and 21 shader classes passed. Inherited BC5/BC7 lossy-pattern failures remain; output matches parent. Additional Ghost FPS gain not measured. Four private QUASAR ABI v1 extensions plus RGB8/P010."
        (OUT / "meta.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    if args.revision == 3:
        meta["description"] = "Xclipse 940 runtime candidate: fixes the observed Wine/Bionic ADPF library dependency conflict using LOCAL handles. Real ADPF session/report test passed; game FPS gain pending. GPU/shader inputs and cache UUID match Throughput2. Four private QUASAR extensions; inherited BC5/BC7 fidelity limits remain."
        (OUT / "meta.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    if args.revision == 4:
        meta["description"] = "Xclipse 940: skips CPU diagnostic formatting when driver logging is off; verified platform crypto reuse for ADPF and explicit failure stages. Targeted GPU and runtime probes passed. Shader/cache identity preserved. Actual game ADPF and FPS benefit unconfirmed; inherited BC5/BC7 limitations remain."
        (OUT / "meta.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    driver_zip = OUT / f"Quasar-v0.2.6-quasar4-throughput{revision}-AdrenoTools.zip"
    compat.archive(driver_zip, [(n, (OUT / n).read_bytes()) for n in ("meta.json", "vulkan.quasar.so")])
    with zipfile.ZipFile(driver_zip) as z:
        if z.namelist() != ["meta.json", "vulkan.quasar.so"] or hashlib.sha256(z.read("vulkan.quasar.so")).hexdigest() != sha(library):
            raise ValueError("Incorrect AdrenoTools layout")
    readme = '''# Quasar 4 Throughput — candidata Xclipse 940

Importe Quasar-v0.2.6-quasar4-throughput-AdrenoTools.zip no AdrenoTools/Winlator
e selecione **Quasar 4 Throughput**. ZIP com meta.json e vulkan.quasar.so na raiz.
Não precisa recompilar Wrapper nem configurar variáveis para esta otimização.
Wrapper/Wine continuam determinando o encaminhamento das extensões na rota Windows.

## Mudança de desempenho

Drena VS/PS/CS antes dos flushes timestamp CB/DB, em vez de depois de cada
draw/dispatch. Flushes extras de CB pixel/metadata ficam nos draws internos
meta. Barreiras Vulkan, PWS e dependências normais permanecem. Isso reduz
trabalho repetido; não força clocks e não ignora limites térmicos do sistema.
Override de diagnóstico da política anterior:
RADV_XCLIPSE_HANG_WA=1 RADV_XCLIPSE_CBFLUSH=all.

As quatro extensões privadas ABI v1 ficam ativas por padrão só no Xclipse 940.
Um override explícito RADV_QUASAR_EXPERIMENTAL_EXTENSIONS=0 ou a propriedade
debug.radv_quasar_extensions=0 ainda desativa. Hints HIGH/MAX exigem uso pela
aplicação; apenas anunciar extensões não aumenta FPS.

## Compatibilidade preservada

- RGB8 UNORM -> RGBA8 nos usos validados 2D optimal, uma amostra,
  sampled/transfer/host copy e flags=0. Quatro bytes/pixel; não amplia para
  storage, attachments, blit, sRGB/BGR, sparse/mutable ou AHB RGB8.
- P010 AHB com acesso CPU e layouts Samsung reconhecidos: nearest nos
  casos testados, até 1920x1080. GPU-only/layout desconhecido recusados.
  Decoders e câmeras reais continuam sem validação.
- Remove o anúncio de filtros lineares incorretos nos formatos afetados
  de 10/12 bits. Nearest permanece nos usos suportados.
- PVRTC continua sendo conversão externa; este driver não o anuncia.

## Validação

O binário deste ZIP corresponde ao hash das sondas de GPU no SM-S926B.
Draws e blend com readback/guardas, cópias/barreiras, dispatch chain,
host streaming, geometria, tessellation, scratch, texturas BC1/BC3 e API
QUASAR passaram. Stress de color/depth/barreiras por 120 segundos passou,
sem mudança dos contadores de falhas GPU durante as sondas.

Tempos sintéticos de GPU constam em artifact.json e nos resultados brutos.
**Ganho de FPS no Ghost não foi medido.** Não houve CTS nem teste longo de
jogos com esta candidata. Não declara correção das texturas ausentes no Ghost
ou dos materiais do RE2. Mantenha a build anterior para comparar/retornar.

## Fontes

Quasar4-throughput-source.zip inclui patches, perfil, SDK privado, fontes
Quasar, scripts, sondas, evidência de validação e licenças Mesa.
Base Mesa 26.3-devel e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35.
Siga a ordem do profile.json; o delta de desempenho é o último patch.
'''
    if args.revision == 2:
        readme = readme.replace("Quasar 4 Throughput", "Quasar 4 Throughput 2").replace("quasar4-throughput-", "quasar4-throughput2-").replace("Quasar4-throughput-source", "Quasar4-throughput2-source")
        readme += '''
## Candidata 2: agendamento de shaders

Acrescenta os hints s_delay_alu do ACO por padrão, mantendo PS/CS wave64,
VOPD desligado e precisão. O UUID de cache recebe uma identidade de política
para não reutilizar binários antigos por engano. Não apaga os caches anteriores.
**A primeira abertura pode recompilar shaders.**
As 21 classes FP32/i32 tiveram resultados de pixels byte a byte idênticos ao
pai. Ganhos de GPU sintéticos pequenos, cerca de 1–2% em vários casos e 8%
na divisão inteira; isso não é ganho de FPS garantido no Ghost. PS wave32
foi rejeitado por regressão e não integra o pacote. RADV_XCLIPSE_DELAY_ALU=0
restaura a política de compilação anterior para diagnóstico.

Limite adicional: os padrões complexos BC5/BC7 convertidos para ASTC falham
na comparação à referência CPU com tolerância de um byte. Os pixels da
build anterior e desta candidata são byte a byte idênticos nesses testes.
Essa perda de fidelidade já existia e não foi corrigida aqui. Testes básicos
BC1/BC3 passaram. Não apresentar esta build como correção completa de BCn
nem como solução das texturas ausentes do Ghost.
'''
    if args.revision == 3:
        readme = '''# Quasar 4 Throughput 3 — backend ADPF

Importe Quasar-v0.2.6-quasar4-throughput3-AdrenoTools.zip e selecione
**Quasar 4 Throughput 3** no Winlator. ZIP AdrenoTools puro: meta.json e
vulkan.quasar.so na raiz. A instalação não exige novo Wrapper ou PC.

Corrige a falha de carregamento libandroid.so/sqlite/OpenSSL observada no
processo Wine/Bionic. Usa a dependência de criptografia do Android com
RTLD_LOCAL só nessa falha específica, mantendo OpenSSL 3 separado. Não
injeta símbolos globais ou substitui uma biblioteca já carregada. Se o
layout/namespace/símbolos não permitirem, os hints ficam indisponíveis.
Esse fallback depende do ambiente Android e não é garantia do NDK.

Uma sessão ADPF real foi aceita no SM-S926B; reportActualWorkDuration
retornou zero. Testes de falha, concorrência e finalização passaram. A
sonda pelo Wrapper executou submits vazios e finalizou corretamente,
usando o preload de sistema necessário para iniciar aquele loader.
**O funcionamento dentro do Ghost sem preload e o ganho de FPS precisam
ser conferidos na próxima abertura.** ADPF continua sendo uma solicitação
ao sistema, sem forçar clocks ou ignorar limites térmicos/bateria.

Mantém os shaders, layouts e políticas GPU da Throughput2. O UUID do cache
foi verificado igual ao pai para reaproveitar shaders compatíveis; os
caches anteriores permanecem. Não promete eliminar qualquer compilação
que o jogo precise fazer. O ADPF automático mantém o target anterior de
30 FPS e usa intervalos inferidos, sem inventar tempo de trabalho da GPU.

Preserva as quatro extensões privadas ABI v1 e as correções limitadas de
RGB8/P010/filtragem. RGB8 usa RGBA8 internamente, nos usos validados; P010
fica nos layouts Samsung com acesso CPU reconhecidos e nearest. Sem
validação nova de decoder/câmera real. PVRTC continua conversão externa.

Sondas de renderização pertencem ao componente pai; não foram repetidas
com este delta runtime. Perdas de fidelidade BC5/BC7 da conversão ASTC
continuam; este pacote não declara correção das texturas ausentes do Ghost
ou materiais do RE2. Sem CTS ou ganho de FPS quantificado.

Quasar4-throughput3-source.zip contém patches, perfis, SDK, fontes Quasar,
scripts, testes e licenças. artifact.json associa validação e hashes.
Base Mesa e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35. O override de cache
só é válido para este delta runtime com codegen igual ao pai; alterações
futuras de GPU/compilador precisam de uma identidade nova.
'''
    if args.revision == 4:
        readme = (PROFILE / "README.md").read_text(encoding="utf-8")
    (OUT / "LEIA-ME.md").write_text(readme, encoding="utf-8")
    files = [("LEIA-ME.md", readme.encode()), ("source/BASE_MESA_COMMIT.txt", (profile["base"] + "\n").encode())]
    for name in profile["series"]:
        path = (MODULE / "radv-integration/mesa-26.3-devel" / name).resolve()
        files.append(("source/" + path.relative_to(MODULE).as_posix(), path.read_bytes()))
    profile_dirs = ["magellan-quasar4-throughput", "magellan-quasar4-compat"]
    if args.revision >= 2: profile_dirs.append("magellan-quasar4-throughput2")
    if args.revision >= 3: profile_dirs.append("magellan-quasar4-throughput3")
    if args.revision >= 4: profile_dirs.append("magellan-quasar4-throughput4")
    for dirname in profile_dirs:
        for filename in ("profile.json", "README.md"):
            path = MODULE / "radv-integration" / dirname / filename
            files.append(("source/" + path.relative_to(MODULE).as_posix(), path.read_bytes()))
    for dirname in ("extensions", "src", "include"):
        for path in sorted((MODULE / dirname).rglob("*")):
            if path.is_file() and "__pycache__" not in path.parts:
                files.append(("source/" + path.relative_to(MODULE).as_posix(), path.read_bytes()))
    for name in ("prepare-quasar4-throughput.py", "package-quasar4-throughput.py", "collect-gpu-throughput.py",
                 "prepare-quasar4-compat.py", "package-quasar4-compat.py", "verify-mesa-series.py",
                 "build-radv-android.ps1", "run-gpu-throughput-device.sh", "install-quasar4-throughput.py"):
        path = MODULE / "scripts" / name
        files.append(("source/scripts/" + name, path.read_bytes()))
    for name in ("vk-draw-throughput-bench.c", "vk-geom-probe.c", "vk-image-memory-probe.c", "vk-scenes.c", "vk-quasar-hints-probe.c"):
        path = MODULE / "tools" / name
        files.append(("source/tools/" + name, path.read_bytes()))
    for dirname in ("geom", "scenes"):
        for path in sorted((MODULE / "tests/graphics" / dirname).glob("*")):
            if path.is_file():
                files.append(("source/" + path.relative_to(MODULE).as_posix(), path.read_bytes()))
    for path in sorted((source / "licenses").rglob("*")):
        if path.is_file():
            files.append(("source/mesa-licenses/" + path.relative_to(source / "licenses").as_posix(), path.read_bytes()))
    files.append(("validation/gpu-probes.json", EVIDENCE.read_bytes()))
    if args.revision == 2:
        for name in ("prepare-quasar4-throughput2.py", "run-shader-throughput-device.sh", "collect-shader-throughput.py"):
            path = MODULE / "scripts" / name
            files.append(("source/scripts/" + name, path.read_bytes()))
        for name in ("vk-shader-throughput-bench.c", "vk-alu-bench.c"):
            path = MODULE / "tools" / name
            files.append(("source/tools/" + name, path.read_bytes()))
        for name in ("vk-bcn-pattern-probe.c", "vk-bcn-bench.inc", "vk-bcn-state.inc", "vk-async-upload.inc"):
            path = MODULE / "tools" / name
            files.append(("source/tools/" + name, path.read_bytes()))
        files.append(("source/tests/graphics/alu/alu.frag", (MODULE / "tests/graphics/alu/alu.frag").read_bytes()))
        files.append(("validation/shader-readback.frag", (MODULE / "build-shader-throughput-20261012/shader-readback.frag").read_bytes()))
        files.append(("validation/shader-comparison.json", (EVIDENCE.parent / "shader-comparison.json").read_bytes()))
    if args.revision == 3:
        for name in ("prepare-quasar4-throughput2.py", "prepare-quasar4-throughput3.py"):
            path = MODULE / "scripts" / name
            files.append(("source/scripts/" + name, path.read_bytes()))
        for name in ("android-adpf-loader-probe.c", "vk-cache-identity-probe.c"):
            path = MODULE / "tools" / name
            files.append(("source/tools/" + name, path.read_bytes()))
        for name in ("android_performance_loader_device.c", "adpf_service_device.c", "adpf_lifecycle_device.c"):
            path = MODULE / "tests" / name
            files.append(("source/tests/" + name, path.read_bytes()))
        files.append(("source/radv-integration/magellan-quasar4-throughput3/vk_android_performance_loader.h", (PROFILE / "vk_android_performance_loader.h").read_bytes()))
        for path in sorted((EVIDENCE.parent / "raw").glob("*.log")):
            files.append(("validation/" + path.name, path.read_bytes()))
    if args.revision == 4:
        for name in ("prepare-quasar4-throughput2.py", "prepare-quasar4-throughput3.py", "prepare-quasar4-throughput4.py"):
            files.append(("source/scripts/" + name, (MODULE / "scripts" / name).read_bytes()))
        for name in ("android-adpf-loader-probe.c", "vk-cache-identity-probe.c"):
            files.append(("source/tools/" + name, (MODULE / "tools" / name).read_bytes()))
        for name in ("android_performance_loader4_device.c", "adpf_service_device.c", "adpf_lifecycle_device.c"):
            files.append(("source/tests/" + name, (MODULE / "tests" / name).read_bytes()))
        for version in (3, 4):
            path = MODULE / f"radv-integration/magellan-quasar4-throughput{version}/vk_android_performance_loader.h"
            files.append(("source/" + path.relative_to(MODULE).as_posix(), path.read_bytes()))
        for path in sorted((EVIDENCE.parent / "raw").glob("*.log")):
            files.append(("validation/" + path.name, path.read_bytes()))
    source_zip = OUT / f"Quasar4-throughput{revision}-source.zip"
    compat.archive(source_zip, files)
    validation = dict(evidence, source_replay="PASS", source_profile_sha256=sha(PROFILE / "profile.json"),
        adrenotools_layout="PASS", private_extensions=4, private_dispatch_strings=10,
        driver_bytes=library.stat().st_size, driver_zip=driver_zip.name, driver_zip_sha256=sha(driver_zip),
        source_zip_sha256=sha(source_zip), direct_frequency_control=False)
    if args.revision == 2:
        validation["shader_comparison"] = shader_evidence
    (OUT / "artifact.json").write_text(json.dumps(validation, indent=2) + "\n", encoding="utf-8")
    shutil.copyfile(driver_zip, Path("C:/Users/usuario/Downloads") / driver_zip.name)
    print(f"quasar4_throughput_package=PASS zip={driver_zip} sha256={sha(driver_zip)}")
    print("game_fps_measured=false")


if __name__ == "__main__":
    main()
