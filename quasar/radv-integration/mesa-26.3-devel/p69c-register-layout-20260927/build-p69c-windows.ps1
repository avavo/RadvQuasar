param(
    [string]$Root = 'C:\Users\marik\qbuild',
    [string]$QuasarSource = "$PSScriptRoot\..\..\..",
    [string]$Python = "$env:USERPROFILE\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe",
    [int]$Jobs = 6,
    [switch]$SkipRef   # keep an existing out\icd_ref.so and build only the P6.9c ICD
)
# Builds, on Windows without git, the two ICDs and the triangle harness for P6.9c:
#   out\icd_ref.so   Mesa e1f3f372 + 0001..0007 + P6.3 ctx-init header   (P6.9 reference)
#   out\icd_p69c.so  the same + 0008 header + 0009 knobs                  (knobs default off)
#   out\vktri        quasar/tools/vk-triangle-offscreen.c
# $Root\mesa must already hold the patched tree (series applied, see README); the two
# variants differ only in the six files under $Root\variants\{ref,p69c}, swapped in here so
# the second build is incremental. Meson options are those of build-jim-radv-reference.ps1.
# 'Continue': under Windows PowerShell 5.1, 'Stop' turns the first stderr line of meson/ninja
# (merged with 2>&1) into a terminating error. Failures are checked via $LASTEXITCODE instead.
$ErrorActionPreference = 'Continue'
$mesa = "$Root\mesa"; $build = "$Root\build"; $out = "$Root\out"
$ndk = "$Root\android-ndk-r29"
$bin = "$ndk\toolchains\llvm\prebuilt\windows-x86_64\bin"
$ninja = "$Root\pydeps\bin\ninja.exe"
$glslang = "$Root\glslang\bin"
$quasar = (Resolve-Path $QuasarSource).Path
foreach ($p in $mesa, $bin, $ninja, "$glslang\glslangValidator.exe", $Python, "$quasar\src\sgpu_config.c") {
    if (-not (Test-Path -LiteralPath $p)) { throw "missing: $p" }
}
if ((Get-Content "$mesa\VERSION" -Raw).Trim() -ne '26.3.0-devel') { throw 'unexpected Mesa VERSION' }
New-Item -ItemType Directory -Force $out | Out-Null

$env:PYTHONPATH = "$Root\pydeps"
$env:PATH = "$glslang;$Root\pydeps\bin;$env:PATH"

function Use-Variant([string]$name) {
    $src = "$Root\variants\$name"
    Get-ChildItem $src -Recurse -File | ForEach-Object {
        $dst = Join-Path $mesa $_.FullName.Substring($src.Length + 1)
        Copy-Item $_.FullName $dst -Force
        # Copy-Item keeps the source mtime; an older mtime than the objects makes ninja skip the
        # rebuild and silently ship the previous variant (it happened: both ICDs had one hash).
        (Get-Item -LiteralPath $dst).LastWriteTime = Get-Date
    }
    Write-Host "variant $name in place"
}

function Build-Icd([string]$name) {
    & $ninja -C $build 'src/amd/vulkan/libvulkan_radeon.so' -j $Jobs 2>&1 | Tee-Object -FilePath "$out\build-$name.log" | Select-Object -Last 3
    if ($LASTEXITCODE) { throw "ninja failed for $name (see $out\build-$name.log)" }
    $so = "$build\src\amd\vulkan\libvulkan_radeon.so"
    $hdr = (& "$bin\llvm-readelf.exe" -h $so) -join "`n"
    if ($hdr -notmatch 'Machine:\s+AArch64' -or $hdr -notmatch 'Type:\s+DYN') { throw "$name is not an AArch64 shared object" }
    Copy-Item $so "$out\icd_$name.so" -Force
    Write-Host ("icd_{0}.so {1}" -f $name, (Get-FileHash "$out\icd_$name.so").Hash)
}

# 1. Reference ICD (configures the build directory on first use).
Use-Variant 'ref'
if (-not (Test-Path "$build\build.ninja")) {
    $cross = "$Root\cross.ini"
    $f = { param($x) (Join-Path $bin $x).Replace('\', '/') }
@"
[binaries]
c = '$(& $f 'aarch64-linux-android34-clang.cmd')'
cpp = '$(& $f 'aarch64-linux-android34-clang++.cmd')'
ar = '$(& $f 'llvm-ar.exe')'
nm = '$(& $f 'llvm-nm.exe')'
strip = '$(& $f 'llvm-strip.exe')'

[built-in options]
cpp_link_args = ['-static-libstdc++']

[properties]
needs_exe_wrapper = true

[host_machine]
system = 'android'
cpu_family = 'aarch64'
cpu = 'aarch64'
endian = 'little'
"@ | Set-Content -LiteralPath $cross -Encoding ascii
    $options = @(
        '--cross-file', $cross,
        '-Dbuildtype=debugoptimized', '-Db_ndebug=true',
        '-Dplatforms=android', '-Dplatform-sdk-version=34',
        '-Dandroid-stub=true', '-Dandroid-strict=false',
        '-Dandroid-libbacktrace=disabled',
        '-Dvulkan-drivers=amd', '-Dgallium-drivers=[]',
        '-Dvulkan-layers=[]', '-Dtools=[]', '-Dllvm=disabled',
        '-Dzstd=disabled', '-Dlmsensors=disabled', '-Dperfetto=false',
        '-Dglx=disabled', '-Dgbm=disabled', '-Degl=disabled',
        '-Dgles1=disabled', '-Dgles2=disabled',
        '-Dallow-fallback-for=libdrm,perfetto',
        '-Dlibdrm:default_library=static',
        '-Dexpat:default_library=static', '-Dzlib:default_library=static',
        '-Dc_args=-march=armv8.2-a', '-Dcpp_args=-march=armv8.2-a',
        '--force-fallback-for=expat,libdrm,zlib',
        "-Dquasar-source-dir=$($quasar.Replace('\', '/'))"
    )
    & $Python -m mesonbuild.mesonmain setup $build $mesa @options 2>&1 | Tee-Object -FilePath "$out\configure.log" | Select-Object -Last 15
    if ($LASTEXITCODE) { throw "meson setup failed (see $out\configure.log)" }
}
if (-not $SkipRef) { Build-Icd 'ref' }
elseif (-not (Test-Path "$out\icd_ref.so")) { throw '-SkipRef needs an existing out\icd_ref.so' }

# 2. P6.9c ICD: swap the six files, rebuild incrementally.
Use-Variant 'p69c'
Build-Icd 'p69c'
if ((Get-FileHash "$out\icd_p69c.so").Hash -eq (Get-FileHash "$out\icd_ref.so").Hash) {
    throw 'icd_p69c.so is byte-identical to icd_ref.so: the variant swap did not rebuild'
}

# 3. Triangle harness.
& "$bin\aarch64-linux-android34-clang.cmd" -O2 -Wall -o "$out\vktri" "$quasar\tools\vk-triangle-offscreen.c" -ldl 2>&1 | Tee-Object -FilePath "$out\build-vktri.log"
if ($LASTEXITCODE) { throw 'harness build failed' }

[ordered]@{
    mesa_commit = 'e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35'
    series = '0001, p63/0002, 0003..0007 (ref); + 0008 header + 0009 (p69c)'
    ndk = 'r29'; meson = (& $Python -m mesonbuild.mesonmain --version); ninja = (& $ninja --version)
    glslang = ((& "$glslang\glslangValidator.exe" --version) | Select-Object -First 1)
    icd_ref_sha256 = (Get-FileHash "$out\icd_ref.so").Hash
    icd_p69c_sha256 = (Get-FileHash "$out\icd_p69c.so").Hash
    vktri_sha256 = (Get-FileHash "$out\vktri").Hash
    gpu_tested = $false
} | ConvertTo-Json | Set-Content -LiteralPath "$out\build-manifest.json" -Encoding ascii
Get-Content "$out\build-manifest.json"
