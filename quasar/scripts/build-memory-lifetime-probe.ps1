param(
    [Parameter(Mandatory=$true)][string]$Output,
    [string]$Ndk = "$env:USERPROFILE/android-ndk-r29"
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot/../..").Path
if (Test-Path -LiteralPath $Output) { throw 'Choose a fresh probe directory' }
New-Item -ItemType Directory -Path $Output | Out-Null
$compiler = Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
$source = Join-Path $repo 'quasar/tools/vk-memory-lifetime-probe.c'
$binary = Join-Path $Output 'memory-lifetime-probe'
$flags = @('-std=c11','-O2','-Wall','-Wextra','-Werror',"-I$repo/mesa/include")
& $compiler @flags $source -ldl -lm -o $binary
if ($LASTEXITCODE) { throw 'Memory lifetime probe compilation failed' }
$inputs = @($source, "$repo/quasar/tools/vk-image-memory-probe.c", "$repo/quasar/tools/vk-scenes.c", $compiler, $PSCommandPath)
[ordered]@{
    target = 'aarch64-linux-android34'
    compiler = (& $compiler --version | Out-String).Trim()
    flags = $flags
    inputs = @($inputs | ForEach-Object { [ordered]@{path=$_; sha256=(Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash.ToLowerInvariant()} })
    binary_sha256 = (Get-FileHash -LiteralPath $binary -Algorithm SHA256).Hash.ToLowerInvariant()
} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $Output 'build.json') -Encoding utf8
Write-Output 'memory_lifetime_build=PASS'
