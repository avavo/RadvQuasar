param(
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [string]$Ndk = "$env:USERPROFILE/android-ndk-r29",
    [string]$Glslang = "$env:USERPROFILE/tools/glslang-16.6.0/bin/glslangValidator.exe"
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot/../..").Path
$compiler = Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
if (!(Test-Path -LiteralPath $compiler) -or !(Test-Path -LiteralPath $Glslang)) { throw 'Compiler or glslang missing' }
if (Test-Path -LiteralPath $OutputDirectory) { throw 'Choose a fresh output directory' }
$output = [IO.Path]::GetFullPath($OutputDirectory)
$null = New-Item -ItemType Directory -Path $output
$shader = Join-Path $repo 'quasar/tests/graphics/scenes/bcn-inflight-sample.comp'
& $Glslang -V --target-env vulkan1.1 --spirv-val --vn inflight_sample_spv $shader -o (Join-Path $output 'inflight_sample_spv.h')
if ($LASTEXITCODE) { throw 'Sample shader compilation failed' }
foreach ($name in @('vk-bcn-inflight-memory-probe','vk-bcn-parallel-prepare-probe')) {
    $source = Join-Path $repo "quasar/tools/$name.c"
    & $compiler -std=c11 -O2 -Wall -Wextra -Werror "-I$repo/mesa/include" "-I$output" $source -ldl -lm -pthread -o (Join-Path $output $name)
    if ($LASTEXITCODE) { throw "Compilation failed: $name" }
}
Get-ChildItem -LiteralPath $output -File | ForEach-Object {
    [pscustomobject]@{ file=$_.Name; bytes=$_.Length; sha256=(Get-FileHash -Algorithm SHA256 -LiteralPath $_.FullName).Hash.ToLowerInvariant() }
} | ConvertTo-Json
