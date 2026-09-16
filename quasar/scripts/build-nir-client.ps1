param(
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [switch]$HostOnly,
    [switch]$ConstructorTests,
    [switch]$SessionClient,
    [string]$MesaBuild,
    [string]$Dependencies,
    [string]$Ndk = "$env:LOCALAPPDATA/Android/Sdk/ndk/27.0.12077973"
)
$ErrorActionPreference='Stop'
if ($ConstructorTests -and !$HostOnly) { throw 'ConstructorTests is a host-only executable' }
if ($ConstructorTests -and $SessionClient) { throw 'Select one client' }
$project=(Resolve-Path "$PSScriptRoot/..").Path
# Reuse archived historical Mesa builds/caches without rewriting their contents.
# Callers may select a separately prepared cache without editing the script.
if (!$Dependencies) { $Dependencies=Join-Path $project '../archive/radv-xclipse940/deps-nir-20260907' }
$deps=(Resolve-Path $Dependencies).Path
$mesa=Join-Path $deps 'mesa-24.3.4'
if (!$MesaBuild) { $MesaBuild=Join-Path $deps $(if ($HostOnly) {'build-windows'} else {'build-android'}) }
$MesaBuild=(Resolve-Path $MesaBuild).Path
if (Test-Path -LiteralPath $OutputDirectory) { throw 'Choose a fresh output directory' }
$null=New-Item -ItemType Directory -Path $OutputDirectory
$output=(Resolve-Path $OutputDirectory).Path
$tc=Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64'
$cc=Join-Path $tc 'bin/clang.exe'
$linker=Join-Path $tc 'bin/clang++.exe'
$prefix=@('--target=aarch64-linux-android34')
$linkPrefix=$prefix
if ($HostOnly) {
    $cc=Join-Path $deps 'zig-python/ziglang/zig.exe'; $linker=$cc
    $prefix=@('cc','-target','x86_64-windows-gnu')
    $linkPrefix=@('c++','-target','x86_64-windows-gnu')
}
# Mesa defines are ABI-sensitive (notably NIR debug structs); inherit the
# selected build's compiler defines rather than maintaining a second config.
$commands=Get-Content "$MesaBuild/compile_commands.json" -Raw | ConvertFrom-Json
$command=($commands | Where-Object file -like '*spirv_to_nir.c' | Select-Object -First 1).command
if (!$command) { throw 'No spirv_to_nir compilation entry found' }
$defines=@([regex]::Matches($command,'-D[A-Za-z_][A-Za-z_0-9]*(?:=(?:0x[0-9A-Fa-f]+|[0-9]+))?') |
    ForEach-Object {$_.Value} | Where-Object {$_ -notmatch '^-DPACKAGE_'})
$flags=@('-std=c11','-Wall','-Wextra','-Werror','-O2','-g',"-I$project/include")+$defines
if ($HostOnly) { $flags=@('-U_WIN32_WINNT','-UWINVER')+$flags }
foreach ($root in @($mesa,$MesaBuild)) {
    foreach ($dir in @('include','src','src/compiler','src/compiler/nir','src/compiler/spirv','src/util/format')) {
        $flags+=@('-isystem',"$root/$dir")
    }
}
$sources=@('tools/sgpu-nir-client.c','src/sgpu_nir_frontend.c','src/sgpu_nir_lower.c',
           'src/sgpu_shader.c','src/sgpu_program.c','src/sgpu_xir.c',
           'src/sgpu_pipeline.c','src/sgpu_pipeline_nir.c')
if ($ConstructorTests) { $sources[0]='tests/test_pipeline_nir.c' }
if ($SessionClient) { $sources[0]='tools/sgpu-nir-session-client.c' }
$linkFlags=@('-Wl,--start-group')
$libs=@('src/compiler/spirv/libvtn.a','src/compiler/nir/libnir.a','src/compiler/libcompiler.a',
        'src/util/libmesa_util.a','src/util/libmesa_util_sse41.a',
        'src/util/blake3/libblake3.a','src/c11/impl/libmesa_util_c11.a')
if (!$HostOnly) {
    $kernel=(Resolve-Path "$project/../vendor/SM-S926B-opensource/SM-S926B_16_Opensource/Kernel/kernel").Path
    $flags+=@('-fPIE',"-I$kernel/include/uapi/drm","-I$kernel/drivers/gpu/drm/samsung/gpu/sgpu")
    $sources+=@('src/sgpu_submit.c','src/sgpu_layout.c','src/sgpu_pipeline_dispatch.c','src/sgpu_pipeline_session.c')
    $linkFlags+=@('-pie','-static-libstdc++','-Wl,-z,max-page-size=16384','-llog','-lm')
} else { $linkFlags+=@('-lws2_32') }
$objects=@()
$headerFiles=@('include/sgpu_nir.h','include/sgpu_shader.h','include/sgpu_program.h','include/sgpu_xir.h',
               'include/sgpu_pipeline.h','include/sgpu_submit.h','src/sgpu_pipeline_internal.h')
if (!$HostOnly) { $headerFiles+=@('include/sgpu_layout.h','src/sgpu_submit_ib.h') }
foreach ($source in $sources) {
    $obj=Join-Path $output ((Split-Path $source -Leaf)+'.o')
    $sourceFlags=$flags
    if ($source -eq 'src/sgpu_submit.c') { $sourceFlags=@($flags | Where-Object {$_ -ne '-D_GNU_SOURCE'}) }
    & $cc @prefix @sourceFlags -c "$project/$source" -o $obj
    if ($LASTEXITCODE) { throw "Compile failed: $source" }
    $objects+=$obj
    Copy-Item -LiteralPath "$project/$source" -Destination $output
}
$binary=Join-Path $output $(if ($HostOnly) {'sgpu-nir-client.exe'} else {'sgpu-nir-client'})
if ($ConstructorTests) { $binary=Join-Path $output 'sgpu-pipeline-nir-test.exe' }
if ($SessionClient) { $binary=Join-Path $output $(if ($HostOnly) {'sgpu-nir-session-client.exe'} else {'sgpu-nir-session-client'}) }
$libPaths=@($libs | ForEach-Object {Join-Path $MesaBuild $_})
& $linker @linkPrefix @objects @linkFlags @libPaths '-Wl,--end-group' -o $binary
if ($LASTEXITCODE) { throw 'NIR client link failed' }
foreach ($header in $headerFiles) { Copy-Item -LiteralPath "$project/$header" -Destination $output }
Copy-Item -LiteralPath "$MesaBuild/compile_commands.json" -Destination "$output/mesa-compile-commands.json"
Copy-Item -LiteralPath $PSCommandPath -Destination $output
@{compiler=(& $cc @prefix --version); flags=$flags; prefix=$prefix; linker=$linker;
  linkPrefix=$linkPrefix; linkFlags=$linkFlags; artifact=(Get-FileHash $binary);
  mesaArchive=(Get-FileHash "$deps/mesa-24.3.4.tar.xz");
  sources=@($sources | ForEach-Object {Get-FileHash "$project/$_"});
  headers=@($headerFiles | ForEach-Object {Get-FileHash "$project/$_"});
  libraries=@($libPaths | ForEach-Object {Get-FileHash $_}); gpuTestsRun=$false
} | ConvertTo-Json -Depth 6 | Set-Content "$output/build-manifest.json" -Encoding utf8
Get-FileHash $binary
