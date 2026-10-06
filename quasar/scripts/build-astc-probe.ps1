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
& $compiler '-std=c11' '-O2' '-Wall' '-Wextra' '-Werror' ('-I'+(Join-Path $MesaSource 'include')) (Join-Path $repo 'quasar/tools/vk-astc-probe.c') '-ldl' '-lm' '-o' (Join-Path $Output 'vk-astc-probe')
if ($LASTEXITCODE) { throw 'ASTC probe compilation failed' }
foreach ($shader in @('fstri.vert','tex.frag')) {
    & $Glslang '--target-env' 'vulkan1.1' '-V' (Join-Path $repo "quasar/tests/graphics/scenes/$shader") '-o' (Join-Path $Output "$shader.spv")
    if ($LASTEXITCODE) { throw 'Shader compilation failed' }
}
Write-Output "astc_probe_build=PASS gpu_tested=0 output=$Output"
