param(
    [Parameter(Mandatory=$true)][string]$MesaSource,
    [string]$Ndk = 'C:\Users\usuario\android-ndk-r29',
    [string]$Python = 'C:\Users\usuario\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe',
    [string]$Glslang = 'C:\Users\usuario\tools\glslang-16.6.0\bin\glslangValidator.exe',
    [string]$Output
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (!$Output) { $Output = Join-Path $repo 'quasar\build-p72-audit-20261001' }
$Output = [IO.Path]::GetFullPath($Output)
$compiler = Join-Path $Ndk 'toolchains\llvm\prebuilt\windows-x86_64\bin\aarch64-linux-android34-clang.cmd'
$registry = Join-Path $MesaSource 'src\vulkan\registry\vk.xml'
$header = Join-Path $MesaSource 'include\vulkan\vulkan_core.h'
New-Item -ItemType Directory -Force -Path $Output | Out-Null
& $Python (Join-Path $PSScriptRoot 'gen-vk-capability-fields.py') $registry $header (Join-Path $Output 'vk-capability-fields.h')
if ($LASTEXITCODE) { throw 'Capability field generation failed' }
$flags = @('-std=c11','-O2','-Wall','-Wextra','-Werror',('-I'+(Join-Path $MesaSource 'include')),('-I'+$Output))
foreach ($tool in @('vk-capability-audit','vk-dxvk-probe','vk-p71e-memory-audit')) {
    $libraries = @('-ldl','-lm')
    if ($tool -eq 'vk-p71e-memory-audit') { $libraries += '-lnativewindow' }
    & $compiler @flags (Join-Path $repo "quasar\tools\$tool.c") @libraries '-o' (Join-Path $Output $tool)
    if ($LASTEXITCODE) { throw "$tool compilation failed" }
}
$shaders = Join-Path $repo 'quasar\tests\graphics\dxvk'
foreach ($shader in @('xfb.vert','robust.comp','resources.comp')) {
    & $Glslang '--target-env' 'vulkan1.1' '-V' (Join-Path $shaders $shader) '-o' (Join-Path $Output "$shader.spv")
    if ($LASTEXITCODE) { throw "$shader compilation failed" }
}
foreach ($mode in 0..3) {
    & $Glslang '--target-env' 'vulkan1.1' '-V' "-DPROBE_MODE=$mode" (Join-Path $shaders 'robust.comp') '-o' (Join-Path $Output "robust-$mode.comp.spv")
    if ($LASTEXITCODE) { throw "Specialized robust shader $mode failed" }
}
$inputs = @($registry,$header,$compiler,(Join-Path $Ndk 'toolchains\llvm\prebuilt\windows-x86_64\bin\clang.exe'),$Glslang,
    (Join-Path $repo 'quasar\tools\vk-scenes.c'),
    (Join-Path $repo 'quasar\tools\vk-dxvk-probe.c'),
    (Join-Path $repo 'quasar\tools\vk-capability-audit.c'),
    (Join-Path $repo 'quasar\tools\vk-p71e-memory-audit.c'),
    (Join-Path $repo 'quasar\docs\level2-20260929\tools\vk_ahb_probe.c'),
    (Join-Path $PSScriptRoot 'gen-vk-capability-fields.py'),$PSCommandPath)
$inputs += (Get-ChildItem -LiteralPath $shaders -File).FullName
$outputs = @('vk-capability-fields.h','vk-capability-audit','vk-dxvk-probe','vk-p71e-memory-audit','xfb.vert.spv','robust.comp.spv','resources.comp.spv')
$outputs += (0..3 | ForEach-Object { "robust-$_.comp.spv" })
$manifest = [ordered]@{
    target = 'aarch64-linux-android34'; flags = $flags
    shader_target = 'vulkan1.1'; compiler_version = (& $compiler '--version' | Out-String).Trim()
    glslang_version = (& $Glslang '--version' | Out-String).Trim()
    inputs = @($inputs | ForEach-Object { [ordered]@{path=$_; sha256=(Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash.ToLowerInvariant()} })
    outputs = @($outputs | ForEach-Object { [ordered]@{name=$_; sha256=(Get-FileHash -LiteralPath (Join-Path $Output $_) -Algorithm SHA256).Hash.ToLowerInvariant()} })
}
$manifest | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $Output 'build-manifest.json') -Encoding UTF8
Write-Output "P7.2 probes built with warnings-as-errors: $Output"
