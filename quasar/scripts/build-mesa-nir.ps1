param(
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [switch]$HostOnly,
    [string]$Dependencies,
    [string]$MesaSource,
    [string]$MesaArchive,
    [string]$MesaVersion = '24.3.4',
    [string]$MesaArchiveSha256 = 'E641AE27191D387599219694560D221B7FEAA91C900BCEC46BF444218ED66025',
    [string]$Ndk="$env:USERPROFILE/android-ndk-r29",
    [string]$Zig="$env:USERPROFILE/tools/zigx/zig-x86_64-windows-0.15.2/zig.exe",
    [string]$Python="$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe",
    [string]$Ninja
)
$ErrorActionPreference='Stop'
$project=(Resolve-Path "$PSScriptRoot/..").Path
if (!$Dependencies) { $Dependencies=Join-Path $project 'deps-nir-20260907' }
$deps=(Resolve-Path $Dependencies).Path
if (!$MesaSource) { $MesaSource=Join-Path $deps 'mesa-24.3.4' }
if (!$MesaArchive) { $MesaArchive=Join-Path $deps 'mesa-24.3.4.tar.xz' }
$mesa=(Resolve-Path $MesaSource).Path
$MesaArchive=(Resolve-Path $MesaArchive).Path
if ((Get-FileHash $MesaArchive).Hash -ne $MesaArchiveSha256) {
    throw 'Mesa archive differs from milestone source'
}
if (Test-Path -LiteralPath $OutputDirectory) { throw 'Choose a fresh Mesa build directory' }
$output=[IO.Path]::GetFullPath($OutputDirectory)
$pythonPackages=Join-Path $deps 'python'
$env:PYTHONPATH=$pythonPackages+';'+$env:PYTHONPATH
if (!$Ninja) { $Ninja=Join-Path $pythonPackages 'bin/ninja.exe' }
if (!(Test-Path -LiteralPath $Python)) { throw 'Python runtime not found' }
if (!(Test-Path -LiteralPath $Ninja)) { throw 'Ninja not found' }
$env:PATH=(Split-Path $Ninja)+';'+$env:PATH
$pythonBinary=(Resolve-Path $Python).Path.Replace('\','/')
$options=@('-Dgallium-drivers=[]','-Dvulkan-drivers=[]','-Dplatforms=[]',
    '-Dglx=disabled','-Degl=disabled','-Dopengl=false','-Dgles1=disabled','-Dgles2=disabled',
    '-Dllvm=disabled','-Dshared-glapi=disabled','-Dxmlconfig=disabled','-Dzlib=disabled',
    '-Dzstd=disabled','-Dlibunwind=disabled','-Dbuild-tests=false','-Dbuildtype=debugoptimized',
    '-Dshader-cache=disabled','-Dexpat=disabled','-Dtools=nir','--wrap-mode=nofallback')
if ([version]$MesaVersion -ge [version]'26.0.0') {
    # Mesa 26 makes libnir a headers-only stub unless a graphics/compute
    # frontend is selected. softpipe is the smallest dependency-free switch;
    # only the explicit compiler archives below are built.
    $options=@($options | ForEach-Object {
        if ($_ -eq '-Dgallium-drivers=[]') {'-Dgallium-drivers=softpipe'}
        elseif ($_ -eq '-Dopengl=false') {'-Dopengl=true'}
        else {$_}
    })
}
if ($HostOnly) {
    $zigBinary=(Resolve-Path $Zig).Path.Replace('\','/')
    $nmBinary=(Resolve-Path (Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-nm.exe')).Path.Replace('\','/')
    $wrapper=(Resolve-Path (Join-Path $PSScriptRoot 'zig-meson-wrapper.py')).Path.Replace('\','/')
    $shimDir=$output+'-tools'
    if (Test-Path -LiteralPath $shimDir) { throw 'Choose a fresh host build/tool directory' }
    $null=New-Item -ItemType Directory -Path $shimDir
    "@echo off`r`n`"$Python`" %*`r`n" |
        Set-Content -LiteralPath (Join-Path $shimDir 'python3.cmd') -Encoding ascii
    $env:PATH=$shimDir+';'+$env:PATH
    $native=$output+'-native.ini'
    @"
[binaries]
c = ['$pythonBinary', '$wrapper', '$zigBinary', 'cc']
cpp = ['$pythonBinary', '$wrapper', '$zigBinary', 'c++']
ar = ['$zigBinary', 'ar']
nm = '$nmBinary'
"@ | Set-Content -LiteralPath $native -Encoding utf8
    $options+=@('--native-file',$native,'-Dmin-windows-version=7')
} else {
    $toolchain=(Resolve-Path (Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64')).Path.Replace('\','/')
    $compat=(Resolve-Path (Join-Path $project 'compat/android')).Path.Replace('\','/')
    $cross=$output+'-cross.ini'
    @"
[binaries]
nm = '$toolchain/bin/llvm-nm.exe'
c = ['$toolchain/bin/clang.exe', '--target=aarch64-linux-android34']
cpp = ['$toolchain/bin/clang++.exe', '--target=aarch64-linux-android34']
ar = '$toolchain/bin/llvm-ar.exe'
strip = '$toolchain/bin/llvm-strip.exe'
python = '$pythonBinary'

[host_machine]
system = 'android'
cpu_family = 'aarch64'
cpu = 'armv8-a'
endian = 'little'

[properties]
needs_exe_wrapper = true

[built-in options]
c_args = ['-I$compat']
cpp_args = ['-I$compat']
cpp_link_args = ['-static-libstdc++', '-Wl,-z,max-page-size=16384', '-llog']
c_link_args = ['-Wl,-z,max-page-size=16384']
"@ | Set-Content -LiteralPath $cross -Encoding utf8
    $options+=@('--cross-file',$cross)
}
& $Python -m mesonbuild.mesonmain setup $output $mesa @options 2>&1 |
    Tee-Object -FilePath "$output-configure.log"
if ($LASTEXITCODE) { throw 'Mesa configuration failed; see preserved configure log' }
$targets=@('src/compiler/spirv/libvtn.a','src/compiler/nir/libnir.a','src/compiler/libcompiler.a',
    'src/util/libmesa_util.a',
    'src/util/blake3/libblake3.a','src/c11/impl/libmesa_util_c11.a')
if ([version]$MesaVersion -ge [version]'26.0.0') {
    $targets+=@('src/util/libmesa_util_simd.a','src/util/libmesa_util_clflush.a',
        'src/util/libmesa_util_clflushopt.a')
} else {
    $targets+='src/util/libmesa_util_sse41.a'
}
if (!$HostOnly) { $targets+='src/compiler/spirv/spirv2nir' }
& $Ninja -C $output @targets -j 6 2>&1 | Tee-Object -FilePath "$output-build.log"
if ($LASTEXITCODE) { throw 'Mesa compilation failed; see preserved build log' }
@{mesaVersion=$MesaVersion; mesaSource=$mesa; options=$options; targets=$targets;
    archive=(Get-FileHash $MesaArchive); hardwareTested=$false
} | ConvertTo-Json -Depth 5 | Set-Content "$output/sgpu-mesa-manifest.json" -Encoding utf8
