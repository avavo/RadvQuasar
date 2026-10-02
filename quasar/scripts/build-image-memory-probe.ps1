param(
    [string]$MesaSource='C:\Users\usuario\AppData\Local\Temp\quasar-external-refs\mesa263-p71b-src',
    [string]$Ndk='C:\Users\usuario\android-ndk-r29',
    [string]$Glslang='C:\Users\usuario\tools\glslang-16.6.0\bin\glslangValidator.exe',
    [string]$Output
)
$ErrorActionPreference='Stop'
$repo=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (!$Output) { $Output=Join-Path $repo 'quasar\build-image-memory-20261001' }
if (Test-Path -LiteralPath $Output) { throw 'Refusing to overwrite a build' }
New-Item -ItemType Directory -Path $Output | Out-Null
$compiler=Join-Path $Ndk 'toolchains\llvm\prebuilt\windows-x86_64\bin\aarch64-linux-android34-clang.cmd'
$flags=@('-std=c11','-O2','-Wall','-Wextra','-Werror',('-I'+(Join-Path $MesaSource 'include')))
$source=Join-Path $repo 'quasar\tools\vk-image-memory-probe.c'
& $compiler @flags $source -ldl -lm -o (Join-Path $Output 'vk-image-memory-probe')
if ($LASTEXITCODE) { throw 'Probe compilation failed' }
$poolSource=Join-Path $repo 'quasar\tools\vk-descriptor-pool-probe.c'
& $compiler @flags $poolSource -ldl -lm -o (Join-Path $Output 'vk-descriptor-pool-probe')
if ($LASTEXITCODE) { throw 'Descriptor pool probe compilation failed' }
foreach ($shader in @('fstri.vert','tex.frag','tex-grad.frag','tex-grad-offset.frag')) {
    & $Glslang '--target-env' 'vulkan1.1' '-V' (Join-Path $repo "quasar\tests\graphics\scenes\$shader") '-o' (Join-Path $Output "$shader.spv")
    if ($LASTEXITCODE) { throw 'Shader compilation failed' }
}
$inputs=@($PSCommandPath,$source,$poolSource,(Join-Path $repo 'quasar\tools\vk-scenes.c'),
    (Join-Path $repo 'quasar\tests\graphics\scenes\fstri.vert'),
    (Join-Path $repo 'quasar\tests\graphics\scenes\tex.frag'),
    (Join-Path $repo 'quasar\tests\graphics\scenes\tex-grad.frag'),
    (Join-Path $repo 'quasar\tests\graphics\scenes\tex-grad-offset.frag'),
    (Join-Path $MesaSource 'include\vulkan\vulkan_core.h'),
    (Join-Path $Ndk 'toolchains\llvm\prebuilt\windows-x86_64\bin\clang.exe'),$Glslang)
$manifest=[ordered]@{
    target='aarch64-linux-android34'; flags=$flags
    compiler=(& $compiler --version | Out-String).Trim()
    inputs=@($inputs | ForEach-Object {[ordered]@{path=$_; sha256=(Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash.ToLowerInvariant()}})
    outputs=@('vk-image-memory-probe','vk-descriptor-pool-probe','fstri.vert.spv','tex.frag.spv','tex-grad.frag.spv','tex-grad-offset.frag.spv' | ForEach-Object {[ordered]@{name=$_; sha256=(Get-FileHash -LiteralPath (Join-Path $Output $_) -Algorithm SHA256).Hash.ToLowerInvariant()}})
}
$manifest | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $Output 'build-manifest.json') -Encoding utf8
Write-Output "image_memory_build=PASS output=$Output"
