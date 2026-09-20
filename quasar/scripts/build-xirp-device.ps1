param(
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [string]$Ndk = "C:\Users\usuario\android-ndk-r29",
    [string]$SgpuUapi,
    [string]$SgpuCp,
    [string]$Client = 'tools/sgpu-xirp-gpu-client.c',
    [string]$Name = 'sgpu-xirp-gpu-client'
)
$ErrorActionPreference = 'Stop'
$project = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$repo = (Resolve-Path (Join-Path $project '..')).Path
if (!$SgpuUapi) {
    $SgpuUapi = Join-Path $repo 'vendor\SM-S926B-opensource\SM-S926B_16_Opensource\Kernel\kernel\include\uapi\drm'
}
if (!$SgpuCp) {
    $SgpuCp = Join-Path $repo 'vendor\SM-S926B-opensource\SM-S926B_16_Opensource\Kernel\kernel\drivers\gpu\drm\samsung\gpu\sgpu'
}
$SgpuUapi = (Resolve-Path $SgpuUapi).Path
$SgpuCp = (Resolve-Path $SgpuCp).Path
foreach ($h in @("$SgpuUapi\sgpu_drm.h", "$SgpuUapi\drm.h", "$SgpuCp\soc15d.h")) {
    if (!(Test-Path -LiteralPath $h)) { throw "Missing vendor header: $h" }
}
if (Test-Path -LiteralPath $OutputDirectory) { throw 'Output already exists; choose a fresh directory.' }
$null = New-Item -ItemType Directory -Path $OutputDirectory
$output = (Resolve-Path $OutputDirectory).Path
$clang = Join-Path $Ndk 'toolchains\llvm\prebuilt\windows-x86_64\bin\clang.exe'
if (!(Test-Path -LiteralPath $clang)) { throw "NDK clang missing: $clang" }
$sysroot = Join-Path $Ndk 'toolchains\llvm\prebuilt\windows-x86_64\sysroot'
$flags = @('--target=aarch64-linux-android34', "--sysroot=$sysroot",
    '-std=c11', '-Wall', '-Wextra', '-Werror', '-O2', '-g', '-fPIE',
    "-ffile-prefix-map=$project=.",
    "-I$project\include", "-I$SgpuUapi", "-I$SgpuCp")
$sources = @('src/sgpu_program.c', 'src/sgpu_xirp.c', 'src/sgpu_isa.c',
             'src/sgpu_submit.c', 'src/sgpu_submit_validate.c',
             'src/sgpu_submit_multi.c', 'src/sgpu_layout.c', $Client) |
    ForEach-Object { Join-Path $project $_ }
$artifact = Join-Path $output $Name
& $clang @flags @sources -pie '-Wl,-z,max-page-size=16384' -o $artifact
if ($LASTEXITCODE) { throw 'Device client build failed' }
# A manifest problem must never invalidate a good binary.
try {
    @{ target='aarch64-linux-android34'; deviceTestsRun=$false
       ndk=@(Get-Content (Join-Path $Ndk 'source.properties'))
       headers=@{ path="$SgpuUapi"; sgpu_drm=(Get-FileHash "$SgpuUapi\sgpu_drm.h").Hash
                  drm=(Get-FileHash "$SgpuUapi\drm.h").Hash
                  soc15d=(Get-FileHash "$SgpuCp\soc15d.h").Hash }
       artifact=@{ name=$Name; sha256=(Get-FileHash -LiteralPath $artifact).Hash }
       sources=@($sources | ForEach-Object { @{ path="$_"; sha256=(Get-FileHash -LiteralPath $_).Hash } })
    } | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $output 'build-manifest.json') -Encoding utf8
} catch {
    Write-Warning "Manifest not written: $_"
}
Write-Output ("Built {0} sha256={1}. Device tests have NOT run." -f $artifact, (Get-FileHash -LiteralPath $artifact).Hash)
