param(
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [switch]$HostOnly,
    [string]$Python='C:/Users/alvaro/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe',
    [string]$Ninja='C:/Users/alvaro/Downloads/ninja-win/ninja.exe'
)
$ErrorActionPreference='Stop'
$project=(Resolve-Path "$PSScriptRoot/..").Path
$deps=Join-Path $project 'deps-nir-20260907'
$mesa=Join-Path $deps 'mesa-24.3.4'
if ((Get-FileHash "$deps/mesa-24.3.4.tar.xz").Hash -ne
    'E641AE27191D387599219694560D221B7FEAA91C900BCEC46BF444218ED66025') {
    throw 'Mesa archive differs from milestone source'
}
if (Test-Path -LiteralPath $OutputDirectory) { throw 'Choose a fresh Mesa build directory' }
$output=[IO.Path]::GetFullPath($OutputDirectory)
$env:PYTHONPATH=Join-Path $deps 'python'
$env:PATH=(Split-Path $Ninja)+';'+$env:PATH
$options=@('-Dgallium-drivers=[]','-Dvulkan-drivers=[]','-Dplatforms=[]',
    '-Dglx=disabled','-Degl=disabled','-Dopengl=false','-Dgles1=disabled','-Dgles2=disabled',
    '-Dllvm=disabled','-Dshared-glapi=disabled','-Dxmlconfig=disabled','-Dzlib=disabled',
    '-Dzstd=disabled','-Dlibunwind=disabled','-Dbuild-tests=false','-Dbuildtype=debugoptimized',
    '-Dshader-cache=disabled','-Dexpat=disabled','--wrap-mode=nofallback')
if ($HostOnly) {
    $options+=@('--native-file',"$PSScriptRoot/nir-windows-native.ini",'-Dmin-windows-version=7')
} else {
    $options+=@('--cross-file',"$PSScriptRoot/nir-android-cross.ini",'-Dtools=nir')
}
& $Python -m mesonbuild.mesonmain setup $output $mesa @options 2>&1 |
    Tee-Object -FilePath "$output-configure.log"
if ($LASTEXITCODE) { throw 'Mesa configuration failed; see preserved configure log' }
$targets=@('src/compiler/spirv/libvtn.a','src/compiler/nir/libnir.a','src/compiler/libcompiler.a',
    'src/util/libmesa_util.a','src/util/libmesa_util_sse41.a',
    'src/util/blake3/libblake3.a','src/c11/impl/libmesa_util_c11.a')
if (!$HostOnly) { $targets+='src/compiler/spirv/spirv2nir' }
& $Ninja -C $output @targets -j 6 2>&1 | Tee-Object -FilePath "$output-build.log"
if ($LASTEXITCODE) { throw 'Mesa compilation failed; see preserved build log' }
@{mesaVersion='24.3.4'; options=$options; targets=$targets;
    archive=(Get-FileHash "$deps/mesa-24.3.4.tar.xz"); hardwareTested=$false
} | ConvertTo-Json -Depth 5 | Set-Content "$output/sgpu-mesa-manifest.json" -Encoding utf8
