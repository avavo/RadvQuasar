param(
    [string]$Ndk = "$env:LOCALAPPDATA\Android\Sdk\ndk\27.0.12077973",
    [string]$SgpuUapi,
    [string]$OutputDirectory,
    [switch]$Analyze
)
$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (!$SgpuUapi) {
    $SgpuUapi = Join-Path $projectRoot '..\vendor\SM-S926B-opensource\SM-S926B_16_Opensource\Kernel\kernel\include\uapi\drm'
}
$SgpuUapi = (Resolve-Path $SgpuUapi).Path
foreach ($header in @('sgpu_drm.h', 'drm.h')) {
    if (!(Test-Path -LiteralPath (Join-Path $SgpuUapi $header))) {
        throw "Missing Samsung UAPI header: $header"
    }
}
if (!$OutputDirectory) { $OutputDirectory = Join-Path $projectRoot 'build-android' }
$null = New-Item -ItemType Directory -Force -Path $OutputDirectory
$OutputDirectory = (Resolve-Path $OutputDirectory).Path
$toolchain = Join-Path $Ndk 'toolchains\llvm\prebuilt\windows-x86_64'
$clang = Join-Path $toolchain 'bin\clang.exe'
if (!(Test-Path -LiteralPath $clang)) { throw "NDK clang missing: $clang" }
$baseArgs = @('--target=aarch64-linux-android34', "--sysroot=$toolchain\sysroot",
    '-std=c11', '-Wall', '-Wextra', '-Werror', '-O2', '-g', '-fPIE',
    "-ffile-prefix-map=$projectRoot=.",
    "-I$projectRoot\include", "-I$SgpuUapi")
$targets = @(
    @{Name='sgpu-sync-probe'; Sources=@('tools/sgpu-sync-probe.c'); Libs=@()},
    @{Name='sgpu-import-probe'; Sources=@('tools/sgpu-import-probe.c'); Libs=@('-ldl')},
    @{Name='sgpu-memory-probe'; Sources=@('src/sgpu_memory.c', 'src/sgpu_layout.c', 'tools/sgpu-memory-probe.c'); Libs=@()},
    @{Name='xclipse-sgpu-probe'; Sources=@('src/sgpu_backend.c', 'src/xclipse_profile.c', 'tools/xclipse-sgpu-probe.c'); Libs=@('-ldl')},
    @{Name='xclipse-profile-test'; Sources=@('src/xclipse_profile.c', 'tests/test_profile.c'); Libs=@()}
)
& $clang --version
Get-Content (Join-Path $Ndk 'source.properties')
Get-FileHash (Join-Path $SgpuUapi 'sgpu_drm.h'), (Join-Path $SgpuUapi 'drm.h') -Algorithm SHA256
$builtArtifacts = @()
foreach ($target in $targets) {
    $sources = @($target.Sources | ForEach-Object { Join-Path $projectRoot $_ })
    $artifact = Join-Path $OutputDirectory $target.Name
    & $clang @baseArgs @sources @($target.Libs) -pie '-Wl,-z,max-page-size=16384' -o $artifact
    if ($LASTEXITCODE) { throw "Build failed: $($target.Name)" }
    Write-Output "Built $artifact"
    if ($Analyze) {
        foreach ($source in $sources) {
            & $clang @baseArgs --analyze '-Xanalyzer' '-analyzer-output=text' $source
            if ($LASTEXITCODE) { throw "Static analysis failed: $source" }
        }
    }
    Get-FileHash -LiteralPath $artifact -Algorithm SHA256
    $builtArtifacts += @{name=$target.Name; sha256=(Get-FileHash -LiteralPath $artifact).Hash;
        sources=@($sources | ForEach-Object { @{path=$_; sha256=(Get-FileHash -LiteralPath $_).Hash} })}
}
$manifest = @{target='aarch64-linux-android34'; deviceTestsRun=$false;
    ndk=(Get-Content (Join-Path $Ndk 'source.properties'));
    headers=@('sgpu_drm.h', 'drm.h' | ForEach-Object {
        @{name=$_; sha256=(Get-FileHash (Join-Path $SgpuUapi $_)).Hash}
    }); artifacts=$builtArtifacts}
$manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $OutputDirectory 'build-manifest.json') -Encoding utf8
Write-Output 'Cross-build complete. Device tests have NOT run.'
