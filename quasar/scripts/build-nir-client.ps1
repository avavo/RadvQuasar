param(
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [switch]$HostOnly,
    [switch]$ConstructorTests,
    [switch]$SessionClient,
    [switch]$RebindClient,
    [switch]$ResourceRebindClient,
    [string]$MesaBuild,
    [string]$MesaSource,
    [string]$MesaArchive,
    [string]$Dependencies,
    [string]$Zig = 'C:/Users/usuario/tools/zigx/zig-x86_64-windows-0.15.2/zig.exe',
    [string]$Ndk = "$env:USERPROFILE/android-ndk-r29"
)
$ErrorActionPreference='Stop'
if ($ConstructorTests -and !$HostOnly) { throw 'ConstructorTests is a host-only executable' }
if (([int]$ConstructorTests.IsPresent+[int]$SessionClient.IsPresent+[int]$RebindClient.IsPresent+[int]$ResourceRebindClient.IsPresent) -gt 1) { throw 'Select one client' }
$project=(Resolve-Path "$PSScriptRoot/..").Path
# Use the current locally rebuilt cache. Historical archived paths are not
# guaranteed to exist in a clean checkout; callers can still select any
# prepared cache explicitly without editing the script.
if (!$Dependencies) { $Dependencies=Join-Path $project 'deps-nir-20260907' }
$deps=(Resolve-Path $Dependencies).Path
if (!$MesaSource) { $MesaSource=Join-Path $deps 'mesa-24.3.4' }
$mesa=(Resolve-Path $MesaSource).Path
if (!$MesaArchive) { $MesaArchive=Join-Path $deps 'mesa-24.3.4.tar.xz' }
$MesaArchive=(Resolve-Path $MesaArchive).Path
$mesaVersion=(Get-Content (Join-Path $mesa 'VERSION') -TotalCount 1).Trim()
$mesaMajor=[int]($mesaVersion.Split('.')[0])
if (!$MesaBuild) {
    $MesaBuild=Join-Path $deps $(if ($HostOnly) {'build-windows-r29-05'} else {'build-android-r29-02'})
}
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
    $cc=(Resolve-Path $Zig).Path; $linker=$cc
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
$flags=@('-std=c11','-Wall','-Wextra','-Werror','-O2','-g',"-I$project/include",
         "-DSGPU_MESA_MAJOR=$mesaMajor")+$defines
if ($HostOnly) { $flags=@('-U_WIN32_WINNT','-UWINVER')+$flags }
foreach ($root in @($mesa,$MesaBuild)) {
    foreach ($dir in @('include','src','src/compiler','src/compiler/nir','src/compiler/spirv','src/util/format')) {
        $flags+=@('-isystem',"$root/$dir")
    }
}
$sources=@('tools/sgpu-nir-client.c','src/sgpu_nir_frontend.c','src/sgpu_nir_lower.c','src/sgpu_nir_explicit.c','src/sgpu_nir_bridge.c',
           'src/sgpu_shader.c','src/sgpu_program.c','src/sgpu_xir.c','src/sgpu_xirp.c',
           'src/sgpu_pipeline.c','src/sgpu_pipeline_nir.c')
if ($ConstructorTests) { $sources[0]='tests/test_pipeline_nir.c' }
if ($SessionClient) { $sources[0]='tools/sgpu-nir-session-client.c' }
if ($RebindClient) { $sources[0]='tools/sgpu-nir-rebind-client.c' }
if ($ResourceRebindClient) { $sources[0]='tools/sgpu-nir-resource-rebind-client.c' }
$linkFlags=@('-Wl,--start-group')
$libs=@('src/compiler/spirv/libvtn.a','src/compiler/nir/libnir.a','src/compiler/libcompiler.a',
        'src/util/libmesa_util.a',
        'src/util/blake3/libblake3.a','src/c11/impl/libmesa_util_c11.a')
if (Test-Path (Join-Path $MesaBuild 'src/util/libmesa_util_sse41.a')) {
    $libs+='src/util/libmesa_util_sse41.a'
} else {
    $libs+=@('src/util/libmesa_util_simd.a','src/util/libmesa_util_clflush.a',
             'src/util/libmesa_util_clflushopt.a')
}
if (!$HostOnly) {
    $kernel=(Resolve-Path "$project/../vendor/SM-S926B-opensource/SM-S926B_16_Opensource/Kernel/kernel").Path
    $flags+=@('-fPIE',"-I$kernel/include/uapi/drm","-I$kernel/drivers/gpu/drm/samsung/gpu/sgpu")
    $sources+=@('src/sgpu_submit.c','src/sgpu_submit_validate.c','src/sgpu_layout.c','src/sgpu_pipeline_dispatch.c','src/sgpu_pipeline_session.c')
    $linkFlags+=@('-pie','-static-libstdc++','-Wl,-z,max-page-size=16384','-llog','-lm')
} else { $linkFlags+=@('-lws2_32') }
$objects=@()
$headerFiles=@('include/sgpu_nir.h','include/sgpu_shader.h','include/sgpu_program.h','include/sgpu_xir.h',
               'include/sgpu_pipeline.h','include/sgpu_submit.h','src/sgpu_pipeline_internal.h')
if (!$HostOnly) { $headerFiles+=@('include/sgpu_layout.h','src/sgpu_submit_ib.h','src/sgpu_submit_validate.h') }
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
if ($RebindClient) { $binary=Join-Path $output $(if ($HostOnly) {'sgpu-nir-rebind-client.exe'} else {'sgpu-nir-rebind-client'}) }
if ($ResourceRebindClient) { $binary=Join-Path $output $(if ($HostOnly) {'sgpu-nir-resource-rebind-client.exe'} else {'sgpu-nir-resource-rebind-client'}) }
$libPaths=@($libs | ForEach-Object {Join-Path $MesaBuild $_})
& $linker @linkPrefix @objects @linkFlags @libPaths '-Wl,--end-group' -o $binary
if ($LASTEXITCODE) { throw 'NIR client link failed' }
foreach ($header in $headerFiles) { Copy-Item -LiteralPath "$project/$header" -Destination $output }
Copy-Item -LiteralPath "$MesaBuild/compile_commands.json" -Destination "$output/mesa-compile-commands.json"
Copy-Item -LiteralPath $PSCommandPath -Destination $output
@{compiler=(& $cc @prefix --version); flags=$flags; prefix=$prefix; linker=$linker;
  linkPrefix=$linkPrefix; linkFlags=$linkFlags; artifact=(Get-FileHash $binary);
  mesaArchive=(Get-FileHash $MesaArchive); mesaSource=$mesa; mesaVersion=$mesaVersion;
  sources=@($sources | ForEach-Object {Get-FileHash "$project/$_"});
  headers=@($headerFiles | ForEach-Object {Get-FileHash "$project/$_"});
  libraries=@($libPaths | ForEach-Object {Get-FileHash $_}); gpuTestsRun=$false
} | ConvertTo-Json -Depth 6 | Set-Content "$output/build-manifest.json" -Encoding utf8
Get-FileHash $binary
