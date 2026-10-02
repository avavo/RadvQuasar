param(
    [string]$MesaSource='C:\Users\usuario\AppData\Local\Temp\quasar-external-refs\mesa263-p71b-src',
    [string]$Ndk='C:\Users\usuario\android-ndk-r29',
    [string]$Glslang='C:\Users\usuario\tools\glslang-16.6.0\bin\glslangValidator.exe',
    [Parameter(Mandatory=$true)][string]$Output
)
$ErrorActionPreference='Stop'
$repo=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (Test-Path -LiteralPath $Output) { throw 'Refusing to overwrite a build' }
New-Item -ItemType Directory -Path $Output | Out-Null
$compiler=Join-Path $Ndk 'toolchains\llvm\prebuilt\windows-x86_64\bin\aarch64-linux-android34-clang.cmd'
$flags=@('-std=c11','-O2','-Wall','-Wextra','-Werror',('-I'+(Join-Path $MesaSource 'include')))
$source=Join-Path $repo 'quasar\tools\vk-vertex-stall-probe.c'
& $compiler @flags $source -ldl -lm -o (Join-Path $Output 'vk-vertex-stall-probe')
if ($LASTEXITCODE) { throw 'Vertex probe compilation failed' }
foreach ($shader in @('vcol.vert','vf.frag')) {
    & $Glslang '--target-env' 'vulkan1.1' '-V' (Join-Path $repo "quasar\tests\graphics\scenes\$shader") '-o' (Join-Path $Output "$shader.spv")
    if ($LASTEXITCODE) { throw 'Shader compilation failed' }
}
$inputs=@($PSCommandPath,$source,(Join-Path $repo 'quasar\tools\vk-scenes.c'),
    (Join-Path $repo 'quasar\tools\vk-image-memory-probe.c'),
    (Join-Path $repo 'quasar\tests\graphics\scenes\vcol.vert'),
    (Join-Path $repo 'quasar\tests\graphics\scenes\vf.frag'),
    (Join-Path $MesaSource 'include\vulkan\vulkan_core.h'),
    (Join-Path $Ndk 'toolchains\llvm\prebuilt\windows-x86_64\bin\clang.exe'),$Glslang)
[ordered]@{
    target='aarch64-linux-android34'; flags=$flags
    compiler=(& $compiler --version | Out-String).Trim()
    inputs=@($inputs | ForEach-Object {[ordered]@{path=$_; sha256=(Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash.ToLowerInvariant()}})
    outputs=@('vk-vertex-stall-probe','vcol.vert.spv','vf.frag.spv' | ForEach-Object {[ordered]@{name=$_; sha256=(Get-FileHash -LiteralPath (Join-Path $Output $_) -Algorithm SHA256).Hash.ToLowerInvariant()}})
} | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $Output 'build-manifest.json') -Encoding utf8
Write-Output "vertex_stall_build=PASS output=$Output"
