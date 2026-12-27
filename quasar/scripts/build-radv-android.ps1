param(
    [Parameter(Mandatory=$true)][string]$SourceDirectory,
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [Parameter(Mandatory=$true)][string]$GlslangDirectory,
    [string]$GlslangArchive,
    [string]$QuasarSourceDirectory,
    [switch]$ApplyQuasarOverlay,
    [string]$Ndk = "$env:USERPROFILE/android-ndk-r29",
    [string]$Python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe",
    [string]$PythonPackages,
    [string]$Ninja,
    [switch]$ThinLto,
    [switch]$GenerateProfile,
    [switch]$PortableProfile,
    [string]$ProfileData,
    [ValidateRange(1,16)][int]$Jobs = 6,
    [string]$RadvBuildId,
    [string]$SourceProfile,
    [ValidateSet('debugoptimized','release')][string]$BuildType = 'debugoptimized',
    [string[]]$CDefinitions = @(),
    [string]$ExpectedCommit = 'a1c054214a4a3fdd260e7925429a0221614f7207',
    [string]$ExpectedMesaVersion = '27.0.0-devel',
    [string]$ExpectedGlslangSha256 = '82BF434E69B9BB4829DE7E2B4BC2C5E7A7861E53D66CF75E5CC70F5F694A8D9B'
)

$ErrorActionPreference = 'Stop'

function Get-QuasarFileSha256([string]$LiteralPath) {
    $stream = [IO.File]::OpenRead($LiteralPath)
    $sha = [Security.Cryptography.SHA256]::Create()
    try {
        return [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-', '')
    } finally {
        $sha.Dispose()
        $stream.Dispose()
    }
}
if ($GenerateProfile -and $ProfileData) { throw 'Select profile generation or an existing profile' }
if ($PortableProfile -and !$ProfileData) { throw 'PortableProfile requires ProfileData' }
$profileDataItem = if ($ProfileData) { Get-Item -LiteralPath $ProfileData }
if ($profileDataItem -and ($profileDataItem.PSIsContainer -or !$profileDataItem.Length)) {
    throw 'An indexed LLVM profile file is required'
}
$project = (Resolve-Path "$PSScriptRoot/..").Path
if (!$PythonPackages) { $PythonPackages = Join-Path $project 'deps-nir-20260907/python' }
if (!$Ninja) { $Ninja = Join-Path $PythonPackages 'bin/ninja.exe' }

$source = (Resolve-Path $SourceDirectory).Path
$ndkRoot = (Resolve-Path $Ndk).Path
$pythonBinary = (Resolve-Path $Python).Path
$pythonPackages = (Resolve-Path $PythonPackages).Path
$ninjaBinary = (Resolve-Path $Ninja).Path
$glslangRoot = (Resolve-Path $GlslangDirectory).Path
$glslangValidator = Join-Path $glslangRoot 'glslangValidator.exe'
if (!(Test-Path -LiteralPath $glslangValidator)) {
    throw 'glslangValidator.exe not found in GlslangDirectory'
}

$versionFile = Join-Path $source 'VERSION'
if (!(Test-Path -LiteralPath $versionFile) -or
    ((Get-Content -LiteralPath $versionFile -Raw).Trim() -ne $ExpectedMesaVersion)) {
    throw "Unexpected Mesa version; expected $ExpectedMesaVersion"
}
if ($SourceProfile) {
    $profilePath = (Resolve-Path $SourceProfile).Path
    $profile = Get-Content -LiteralPath $profilePath -Raw | ConvertFrom-Json
    $sourceCommit = $profile.base
    if ($sourceCommit -ne $ExpectedCommit) { throw "Unexpected profile base: $sourceCommit" }
    foreach ($entry in $profile.files_lf_sha256.PSObject.Properties) {
        $entryPath = Join-Path $source $entry.Name
        if ($null -eq $entry.Value) {
            if (Test-Path -LiteralPath $entryPath) { throw "Unexpected source file: $($entry.Name)" }
            continue
        }
        $content = [IO.File]::ReadAllText($entryPath).Replace("`r`n", "`n")
        $hash = [Security.Cryptography.SHA256]::Create()
        try {
            $actual = [BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($content))).Replace('-', '').ToLowerInvariant()
        } finally { $hash.Dispose() }
        if ($actual -ne $entry.Value) { throw "Source profile mismatch: $($entry.Name)" }
    }
} else {
    $sourceCommit = (& git -C $source rev-parse HEAD).Trim()
    if ($LASTEXITCODE -or $sourceCommit -ne $ExpectedCommit) {
        throw "Unexpected source commit: $sourceCommit"
    }
}
if ($QuasarSourceDirectory) {
    if ($ApplyQuasarOverlay) {
        if ($ExpectedMesaVersion -eq '26.3.0-devel') {
            $overlays = @(
                @{ Name = 'mesa-26.3-devel/0001-xclipse940-quasar.patch';
                   File = 'src/amd/vulkan/radv_pipeline_compute.c'; Pattern = 'RADV_QUASAR_INSTALL' }
            )
        } elseif ($ExpectedMesaVersion -eq '26.2.1') {
            $overlays = @(
                @{ Name = '0001-quasar-nir-shadow.patch'; File = 'meson.options'; Pattern = "'quasar-source-dir'" },
                @{ Name = '0002-quasar-940-profile.patch'; File = 'src/amd/common/ac_gpu_info.h'; Pattern = 'AC_XCLIPSE_940' },
                @{ Name = '0003-quasar-compute-install.patch'; File = 'src/amd/vulkan/radv_pipeline_compute.c'; Pattern = 'RADV_QUASAR_INSTALL' }
            )
        } else {
            throw "No reviewed overlay series for Mesa $ExpectedMesaVersion"
        }
        foreach ($overlaySpec in $overlays) {
            $overlayName = $overlaySpec.Name
            $signatureFile = Join-Path $source $overlaySpec.File
            if (Select-String -LiteralPath $signatureFile -Pattern $overlaySpec.Pattern -Quiet) {
                continue
            }
            $overlay = (Resolve-Path (Join-Path $project "radv-integration/$overlayName")).Path
            & git -C $source apply --check $overlay 2>$null
            if (!$LASTEXITCODE) {
                & git -C $source apply $overlay
                if ($LASTEXITCODE) { throw "Failed to apply $overlayName" }
                continue
            }
            throw "$overlayName does not apply cleanly; source was left unchanged"
        }
    }

    $mesonOptions = Join-Path $source 'meson.options'
    $computePipeline = Join-Path $source 'src/amd/vulkan/radv_pipeline_compute.c'
    if (!(Select-String -LiteralPath $mesonOptions -Pattern "'quasar-source-dir'" -Quiet) -or
        !(Select-String -LiteralPath $computePipeline -Pattern 'RADV_QUASAR_INSTALL' -Quiet)) {
        throw 'Complete Quasar overlay is absent; pass -ApplyQuasarOverlay on the audited checkout'
    }
}

# Git for Windows may check out Mesa's include/android_stub/sync/sync.h
# symlink as a one-line text file when Developer Mode/symlink support is off.
# Materialise only that exact link target; a real header is never overwritten.
$stubSync = Join-Path $source 'include/android_stub/sync/sync.h'
$stubSyncTarget = Join-Path $source 'include/android_stub/android/sync.h'
if ((Test-Path -LiteralPath $stubSync) -and (Test-Path -LiteralPath $stubSyncTarget) -and
    ((Get-Content -LiteralPath $stubSync -Raw).Trim() -eq '../android/sync.h')) {
    Copy-Item -LiteralPath $stubSyncTarget -Destination $stubSync -Force
}

# The official glslang release contains glslang.exe. The reviewed setup used an
# identical copy named glslangValidator.exe because Mesa looks up that name.
$glslangArchiveItem = $null
if ($GlslangArchive) {
    $glslangArchiveItem = Get-Item -LiteralPath (Resolve-Path $GlslangArchive).Path
} else {
    $candidate = Join-Path (Split-Path (Split-Path $glslangRoot)) 'glslang-16.6.0.zip'
    if (Test-Path -LiteralPath $candidate) { $glslangArchiveItem = Get-Item -LiteralPath $candidate }
}
if ($glslangArchiveItem -and
    (Get-QuasarFileSha256 -LiteralPath $glslangArchiveItem.FullName) -ne $ExpectedGlslangSha256) {
    throw 'glslang release archive hash differs from the reviewed input'
}

if (Test-Path -LiteralPath $OutputDirectory) {
    throw 'Choose a fresh RADV build directory'
}
$output = [IO.Path]::GetFullPath($OutputDirectory)
$null = New-Item -ItemType Directory -Path $output
$toolchain = Join-Path $ndkRoot 'toolchains/llvm/prebuilt/windows-x86_64/bin'
$cross = Join-Path $output 'cross.ini'
$c = (Resolve-Path (Join-Path $toolchain 'aarch64-linux-android34-clang.cmd')).Path.Replace('\','/')
$cpp = (Resolve-Path (Join-Path $toolchain 'aarch64-linux-android34-clang++.cmd')).Path.Replace('\','/')
$ar = (Resolve-Path (Join-Path $toolchain 'llvm-ar.exe')).Path.Replace('\','/')
$nm = (Resolve-Path (Join-Path $toolchain 'llvm-nm.exe')).Path.Replace('\','/')
$strip = (Resolve-Path (Join-Path $toolchain 'llvm-strip.exe')).Path.Replace('\','/')
@"
[binaries]
c = '$c'
cpp = '$cpp'
ar = '$ar'
nm = '$nm'
strip = '$strip'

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
# Windows PowerShell 5.1 writes a BOM with -Encoding utf8, and meson rejects a
# machine file that starts with one ("File contains no section headers").
# The cross file is pure ASCII, so ascii is both correct and BOM-free.

$env:PYTHONPATH = $pythonPackages + ';' + $env:PYTHONPATH
$env:PATH = $glslangRoot + ';' + (Split-Path $ninjaBinary) + ';' + $toolchain + ';' + $env:PATH
$cArguments = '-march=armv8.2-a'
foreach ($definition in $CDefinitions) {
    if ($definition -notmatch '^[A-Z][A-Z0-9_]*=[0-9]+$') { throw "Invalid build definition: $definition" }
    $cArguments += " -D$definition"
}
$options = @(
    '--cross-file', $cross,
    "-Dbuildtype=$BuildType", '-Db_ndebug=true',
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
    "-Dc_args=$cArguments", '-Dcpp_args=-march=armv8.2-a',
    '--force-fallback-for=expat,libdrm,zlib'
)
if ($ThinLto) {
    $options += @('-Db_lto=true', '-Db_lto_mode=thin', "-Db_lto_threads=$Jobs", '-Dallow-broken-lto=true')
}
if ($GenerateProfile) {
    $options += '-Db_pgo=generate'
}
if ($profileDataItem) {
    # Meson's clang b_pgo=use mode reads the indexed profile from the build directory.
    $localProfile = Join-Path $output 'default.profdata'
    if ($PortableProfile) {
        $profdata = Join-Path $toolchain 'llvm-profdata.exe'
        & $pythonBinary "$PSScriptRoot/pgo_profile.py" materialize --llvm-profdata $profdata --build $output --input $profileDataItem.FullName --output $localProfile
        if ($LASTEXITCODE) { throw 'Failed to rebase the portable PGO profile' }
    } else {
        Copy-Item -LiteralPath $profileDataItem.FullName -Destination $localProfile
    }
    $options += '-Db_pgo=use'
}
if ($QuasarSourceDirectory) {
    $quasarSource = (Resolve-Path $QuasarSourceDirectory).Path.Replace('\','/')
    $options += "-Dquasar-source-dir=$quasarSource"
}
if ($RadvBuildId) {
    if ($RadvBuildId -notmatch '^[0-9a-fA-F]{40}$') { throw 'RADV build ID must contain 40 hexadecimal digits' }
    $options += "-Dradv-build-id=$RadvBuildId"
}

& $pythonBinary -m mesonbuild.mesonmain setup $output $source @options 2>&1 |
    Tee-Object -FilePath (Join-Path $output 'quasar-configure.log')
if ($LASTEXITCODE) { throw 'RADV configuration failed; see quasar-configure.log' }
& $ninjaBinary -C $output 'src/amd/vulkan/libvulkan_radeon.so' -j $Jobs 2>&1 |
    Tee-Object -FilePath (Join-Path $output 'quasar-build.log')
if ($LASTEXITCODE) { throw 'RADV compilation failed; see quasar-build.log' }

$artifact = Join-Path $output 'src/amd/vulkan/libvulkan_radeon.so'
if (!(Test-Path -LiteralPath $artifact)) { throw 'RADV artifact was not produced' }
$readelf = Join-Path $toolchain 'llvm-readelf.exe'
$elfHeader = (& $readelf -h $artifact) -join "`n"
if ($elfHeader -notmatch 'Machine:\s+AArch64' -or $elfHeader -notmatch 'Type:\s+DYN') {
    throw 'RADV output is not an AArch64 shared object'
}
$glslangVersion = (& $glslangValidator --version) -join "`n"
$artifactItem = Get-Item -LiteralPath $artifact
@{
    source = $source
    sourceCommit = $sourceCommit
    sourceProfileSha256 = if ($SourceProfile) {
        (Get-QuasarFileSha256 -LiteralPath $profilePath).ToLowerInvariant()
    } else { $null }
    mesaVersion = $ExpectedMesaVersion
    ndk = $ndkRoot
    target = 'aarch64-linux-android34'
    buildType = $BuildType
    thinLto = [bool]$ThinLto
    profileGeneration = [bool]$GenerateProfile
    portableProfile = [bool]$PortableProfile
    profileDataSha256 = if ($profileDataItem) {
        (Get-QuasarFileSha256 -LiteralPath $profileDataItem.FullName)
    } else { $null }
    cArguments = $cArguments
    glslangVersion = $glslangVersion
    glslangArchiveSha256 = if ($glslangArchiveItem) {
        (Get-QuasarFileSha256 -LiteralPath $glslangArchiveItem.FullName)
    } else { $null }
    quasarSource = if ($QuasarSourceDirectory) { $quasarSource } else { $null }
    quasarShadowCompiled = [bool]$QuasarSourceDirectory
    quasarInstallCompiled = [bool]$QuasarSourceDirectory
    xclipse940ProfileCompiled = [bool]$QuasarSourceDirectory
    artifact = $artifact
    artifactBytes = $artifactItem.Length
    artifactSha256 = (Get-QuasarFileSha256 -LiteralPath $artifact)
    gpuTested = $false
    safeForXclipse940 = $false
    requiresDeviceValidation = [bool]$QuasarSourceDirectory
} | ConvertTo-Json -Depth 4 |
    Set-Content -LiteralPath (Join-Path $output 'quasar-radv-build-manifest.json') -Encoding utf8

Write-Host "RADV reference build complete: $artifact"
if ($QuasarSourceDirectory) {
    Write-Host 'Xclipse 940 profile and opt-in Quasar compute installer are compiled in.'
    Write-Host 'The normal ACO path remains the default; use RADV_QUASAR_INSTALL=1 only for the audited shader ABI.'
    Write-Warning 'The build manifest remains gpuTested=false/safeForXclipse940=false until a separate device report validates this exact hash.'
} else {
    Write-Warning 'BUILD-ONLY: this unprofiled reference driver must not be loaded on Xclipse 940.'
}
