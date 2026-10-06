param(
    [Parameter(Mandatory)][string]$MesaSource,
    [Parameter(Mandatory)][string]$Output,
    [string]$Ndk='C:/Users/usuario/android-ndk-r29',
    [string]$Glslang='C:/Users/usuario/tools/glslang-16.6.0/bin/glslangValidator.exe'
)
$ErrorActionPreference='Stop'
$repo=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (Test-Path -LiteralPath $Output) { throw 'Refusing to overwrite a build' }
New-Item -ItemType Directory -Path $Output | Out-Null
$compiler=Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
$source=Join-Path $repo 'quasar/tools/vk-a8-probe.c'
$flags=@('-std=c11','-O2','-Wall','-Wextra','-Werror',('-I'+(Join-Path $MesaSource 'include')))
& $compiler @flags $source '-ldl' '-lm' '-o' (Join-Path $Output 'vk-a8-probe')
if ($LASTEXITCODE) { throw 'A8 probe compilation failed' }
$shaders=@('fstri.vert','tex.frag','a8pat.frag','pcol.frag')
foreach ($shader in $shaders) {
    & $Glslang '--target-env' 'vulkan1.1' '-V' (Join-Path $repo "quasar/tests/graphics/scenes/$shader") '-o' (Join-Path $Output "$shader.spv")
    if ($LASTEXITCODE) { throw 'Shader compilation failed' }
}
$inputs=@($PSCommandPath,$source,(Join-Path $repo 'quasar/tools/vk-scenes.c'),
    (Join-Path $repo 'quasar/tools/vk-async-upload.inc'),
    (Join-Path $MesaSource 'include/vulkan/vulkan_core.h'),
    (Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe'),$Glslang)
$inputs+=@($shaders | ForEach-Object {Join-Path $repo "quasar/tests/graphics/scenes/$_"})
$outputs=@('vk-a8-probe')+@($shaders | ForEach-Object {"$_.spv"})
[ordered]@{
    target='aarch64-linux-android34'; flags=$flags
    compiler=(& $compiler --version | Out-String).Trim()
    inputs=@($inputs | ForEach-Object {[ordered]@{path=$_; sha256=(Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash.ToLowerInvariant()}})
    outputs=@($outputs | ForEach-Object {[ordered]@{name=$_; sha256=(Get-FileHash -LiteralPath (Join-Path $Output $_) -Algorithm SHA256).Hash.ToLowerInvariant()}})
} | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $Output 'build-manifest.json') -Encoding utf8
Write-Output "cuphead_a8_build=PASS gpu_tested=0 output=$Output"
