param(
    [Parameter(Mandatory=$true)][string]$MesaSource,
    [Parameter(Mandatory=$true)][string]$Output,
    [string]$Ndk='C:\Users\usuario\android-ndk-r29',
    [string]$Glslang='C:\Users\usuario\tools\glslang-16.6.0\bin\glslangValidator.exe'
)
$ErrorActionPreference='Stop'
$repo=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$Output=[IO.Path]::GetFullPath($Output)
New-Item -ItemType Directory -Path $Output -Force | Out-Null
$compiler=Join-Path $Ndk 'toolchains\llvm\prebuilt\windows-x86_64\bin\aarch64-linux-android34-clang.cmd'
& $Glslang --target-env vulkan1.2 -V (Join-Path $repo 'quasar\tests\graphics\dxvk\descriptor-buffer.comp') -o (Join-Path $Output 'descriptor-buffer.comp.spv')
if ($LASTEXITCODE) { throw 'Shader compilation failed' }
foreach ($taskLocal in @(1,64)) {
    & $Glslang --target-env vulkan1.2 -V "-DPROBE_LOCAL_SIZE=$taskLocal" (Join-Path $repo 'quasar\tests\graphics\dxvk\descriptor-image.comp') -o (Join-Path $Output "descriptor-image$taskLocal.comp.spv")
    if ($LASTEXITCODE) { throw "Image shader $taskLocal compilation failed" }
}
& $compiler -std=c11 -O2 -Wall -Wextra -Werror ('-I'+(Join-Path $MesaSource 'include')) (Join-Path $repo 'quasar\tools\vk-descriptor-buffer-probe.c') -ldl -lm -o (Join-Path $Output 'vk-descriptor-buffer-probe')
if ($LASTEXITCODE) { throw 'Probe compilation failed' }
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'run-descriptor-buffer-device.sh') -Destination $Output
$inputs=@($PSCommandPath,$compiler,(Join-Path (Split-Path $compiler -Parent) 'clang.exe'),$Glslang,(Join-Path $MesaSource 'include\vulkan\vulkan_core.h'),(Join-Path $repo 'quasar\tools\vk-descriptor-buffer-probe.c'),(Join-Path $repo 'quasar\tools\vk-scenes.c'),(Join-Path $repo 'quasar\tests\graphics\dxvk\descriptor-buffer.comp'),(Join-Path $repo 'quasar\tests\graphics\dxvk\descriptor-image.comp'),(Join-Path $PSScriptRoot 'run-descriptor-buffer-device.sh'))
[ordered]@{
    compiler_version=(& $compiler --version | Out-String).Trim()
    inputs=@($inputs | ForEach-Object { @{path=$_; sha256=(Get-FileHash -LiteralPath $_).Hash.ToLowerInvariant()} })
    outputs=@('vk-descriptor-buffer-probe','descriptor-buffer.comp.spv','descriptor-image1.comp.spv','descriptor-image64.comp.spv','run-descriptor-buffer-device.sh' | ForEach-Object { @{name=$_; sha256=(Get-FileHash -LiteralPath (Join-Path $Output $_)).Hash.ToLowerInvariant()} })
} | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $Output 'build-manifest.json') -Encoding utf8
