param(
    [string]$MesaSource="$PSScriptRoot/../../mesa",
    [string]$Ndk='C:\Users\usuario\android-ndk-r29',
    [string]$Glslang='C:\Users\usuario\tools\glslang-16.6.0\bin\glslangValidator.exe',
    [Parameter(Mandatory=$true)][string]$Output
)
$ErrorActionPreference='Stop'
$repo=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (Test-Path -LiteralPath $Output) { throw 'Refusing to overwrite a build' }
New-Item -ItemType Directory -Path $Output | Out-Null
$compiler=Join-Path $Ndk 'toolchains\llvm\prebuilt\windows-x86_64\bin\aarch64-linux-android34-clang.cmd'
$flags=@('-std=c11','-O2','-Wall','-Wextra','-Werror',
    '-DHAVE_PTHREAD','-DHAVE_STRUCT_TIMESPEC','-DHAVE_ENDIAN_H',
    '-DHAVE___BUILTIN_CLZ','-DHAVE___BUILTIN_CLZLL','-DHAVE___BUILTIN_CTZ','-DHAVE___BUILTIN_UNREACHABLE',
    ('-I'+(Join-Path $MesaSource 'include')),('-I'+(Join-Path $MesaSource 'src')))
$source=Join-Path $repo 'quasar\tools\vk-bcn-pattern-probe.c'
& $compiler @flags $source -ldl -lm -o (Join-Path $Output 'vk-bcn-pattern-probe')
if ($LASTEXITCODE) { throw 'BCn pattern probe compilation failed' }
$nonuniformSource=Join-Path $repo 'quasar\tools\vk-nonuniform-filter-probe.c'
& $compiler @flags $nonuniformSource -ldl -lm -o (Join-Path $Output 'vk-nonuniform-filter-probe')
if ($LASTEXITCODE) { throw 'Nonuniform filter probe compilation failed' }
foreach ($probe in @('vk-bcn-raw-roundtrip-probe','vk-bcn-image-budget-probe')) {
    & $compiler @flags (Join-Path $repo "quasar\tools\$probe.c") -ldl -lm -o (Join-Path $Output $probe)
    if ($LASTEXITCODE) { throw "$probe compilation failed" }
}
foreach ($shader in @('fstri.vert','tex.frag','tex-material.frag','bcn-state.comp','bcn-array.frag','bcn-volume.frag','nonuniform-bc6h.frag','nonuniform-filter.frag')) {
    $shaderDirectory=if ($shader -eq 'nonuniform-filter.frag') { 'quasar\tests\graphics' } else { 'quasar\tests\graphics\scenes' }
    & $Glslang '--target-env' 'vulkan1.1' '-V' (Join-Path $repo "$shaderDirectory\$shader") '-o' (Join-Path $Output "$shader.spv")
    if ($LASTEXITCODE) { throw 'Shader compilation failed' }
}
$inputs=@($PSCommandPath,$source,$nonuniformSource,(Join-Path $repo 'quasar\tools\vk-scenes.c'),
    (Join-Path $repo 'quasar\tools\vk-bcn-raw-roundtrip-probe.c'),
    (Join-Path $repo 'quasar\tools\vk-bcn-image-budget-probe.c'),
    (Join-Path $repo 'quasar\tools\vk-image-memory-probe.c'),
    (Join-Path $repo 'quasar\tools\vk-async-upload.inc'),
    (Join-Path $repo 'quasar\tools\vk-bcn-state.inc'),
    (Join-Path $repo 'quasar\tools\vk-bcn-bench.inc'),
    (Join-Path $repo 'quasar\tests\graphics\scenes\bcn-state.comp'),
    (Join-Path $repo 'quasar\tests\graphics\scenes\bcn-array.frag'),
    (Join-Path $repo 'quasar\tests\graphics\scenes\bcn-volume.frag'),
    (Join-Path $repo 'quasar\tests\graphics\scenes\nonuniform-bc6h.frag'),
    (Join-Path $repo 'quasar\tests\graphics\nonuniform-filter.frag'),
    (Join-Path $repo 'quasar\tools\vk-image-memory-probe.c'),
    (Join-Path $repo 'quasar\tests\graphics\scenes\fstri.vert'),
    (Join-Path $repo 'quasar\tests\graphics\scenes\tex.frag'),
    (Join-Path $repo 'quasar\tests\graphics\scenes\tex-material.frag'),
    (Join-Path $MesaSource 'src\util\format\texcompress_bptc_tmp.h'),
    (Join-Path $MesaSource 'include\vulkan\vulkan_core.h'),
    (Join-Path $Ndk 'toolchains\llvm\prebuilt\windows-x86_64\bin\clang.exe'),$Glslang)
[ordered]@{
    target='aarch64-linux-android34'; flags=$flags
    compiler=(& $compiler --version | Out-String).Trim()
    inputs=@($inputs | ForEach-Object {[ordered]@{path=$_; sha256=(Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash.ToLowerInvariant()}})
    outputs=@('vk-bcn-pattern-probe','vk-nonuniform-filter-probe','vk-bcn-raw-roundtrip-probe','vk-bcn-image-budget-probe','nonuniform-bc6h.frag.spv','nonuniform-filter.frag.spv','fstri.vert.spv','tex.frag.spv','tex-material.frag.spv','bcn-state.comp.spv','bcn-array.frag.spv','bcn-volume.frag.spv' | ForEach-Object {[ordered]@{name=$_; sha256=(Get-FileHash -LiteralPath (Join-Path $Output $_) -Algorithm SHA256).Hash.ToLowerInvariant()}})
} | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $Output 'build-manifest.json') -Encoding utf8
Write-Output "bcn_pattern_build=PASS output=$Output"
