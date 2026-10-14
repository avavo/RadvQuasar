param(
    [Parameter(Mandatory)][string]$MesaSource,
    [Parameter(Mandatory)][string]$Output,
    [string]$Ndk = "$env:USERPROFILE/android-ndk-r29",
    [string]$Glslang = "$env:USERPROFILE/tools/glslang-16.6.0/bin/glslangValidator.exe",
    [string]$Python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$MesaSource = (Resolve-Path -LiteralPath $MesaSource).Path
if (Test-Path -LiteralPath $Output) { throw 'Choose a fresh probe output directory' }
$Output = [IO.Path]::GetFullPath($Output)
New-Item -ItemType Directory -Path $Output | Out-Null
$compiler = Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
$include = '-I' + (Join-Path $MesaSource 'include')
foreach ($name in @('vk-format-audit-probe', 'vk-rgb8-probe')) {
    & $compiler '-std=c11' '-O2' '-Wall' '-Wextra' '-Werror' $include (Join-Path $repo "quasar/tools/$name.c") '-ldl' '-lm' '-o' (Join-Path $Output $name)
    if ($LASTEXITCODE) { throw "Probe compilation failed: $name" }
}
$registry = Join-Path $MesaSource 'src/vulkan/registry/vk.xml'
& $Python (Join-Path $PSScriptRoot 'generate-gpuinfo-collector.py') $registry (Join-Path $Output 'collector.c')
if ($LASTEXITCODE) { throw 'Collector generation failed' }
& $compiler '-std=c11' '-O2' '-DVK_USE_PLATFORM_ANDROID_KHR' $include (Join-Path $Output 'collector.c') '-ldl' '-o' (Join-Path $Output 'collector')
if ($LASTEXITCODE) { throw 'Collector compilation failed' }
$shaders = @('fstri.vert', 'rgb8-sample.frag', 'format-flat.frag', 'format-storage.comp', 'format-shadow.frag', 'format-stencil.frag')
foreach ($name in $shaders) {
    & $Glslang '--target-env' 'vulkan1.3' '-V' (Join-Path $repo "quasar/tests/graphics/scenes/$name") '-o' (Join-Path $Output "$name.spv")
    if ($LASTEXITCODE) { throw "Shader compilation failed: $name" }
}
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'run-format-p01-device.sh') -Destination (Join-Path $Output 'run.sh')
$inputs = @('quasar/tools/vk-scenes.c', 'quasar/tools/vk-rgb8-probe.c', 'quasar/tools/vk-format-audit-probe.c', 'quasar/scripts/generate-gpuinfo-collector.py', 'quasar/scripts/gpuinfo_formats.py', 'quasar/scripts/run-format-p01-device.sh')
$inputs += $shaders | ForEach-Object { "quasar/tests/graphics/scenes/$_" }
$inputHashes = [ordered]@{}
foreach ($name in $inputs) { $inputHashes[$name] = (Get-FileHash -LiteralPath (Join-Path $repo $name)).Hash.ToLowerInvariant() }
$outputHashes = [ordered]@{}
Get-ChildItem -LiteralPath $Output -File | Sort-Object Name | ForEach-Object { $outputHashes[$_.Name] = (Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant() }
$manifest = [ordered]@{
    api = 'android34'; compiler = $compiler; glslang = $Glslang
    registry_sha256 = (Get-FileHash -LiteralPath $registry).Hash.ToLowerInvariant()
    source_sha256 = $inputHashes; artifacts_sha256 = $outputHashes; gpu_tested = $false
}
$manifest | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $Output 'build.json') -Encoding utf8NoBOM
Write-Output "format_p01_probe_build=PASS gpu_tested=0 output=$Output"
