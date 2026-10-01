param(
    [Parameter(Mandatory=$true)][string]$MesaSource,
    [Parameter(Mandatory=$true)][string]$MesaBuild,
    [string]$Ndk = 'C:\Users\usuario\android-ndk-r29',
    [string]$Output = "$PSScriptRoot\..\build-p71f-0017-20261001"
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$Output = [IO.Path]::GetFullPath($Output)
New-Item -ItemType Directory -Path $Output -Force | Out-Null
$bin = Join-Path $Ndk 'toolchains\llvm\prebuilt\windows-x86_64\bin'
$compiler = Join-Path $bin 'aarch64-linux-android34-clang.cmd'
$flags = @('-std=c11','-O2','-Wall','-Wextra','-Werror',"-I$MesaSource\include")
$sources = @{
    'opaque-probe' = 'quasar\tools\vk-p71f-opaque-probe.c'
    'memory-audit' = 'quasar\tools\vk-p71e-memory-audit.c'
    'ahb-probe' = 'quasar\docs\level2-20260929\tools\vk_ahb_probe.c'
}
foreach ($name in $sources.Keys) {
    $extra = @()
    if ($name -eq 'ahb-probe') { $extra += '-Wno-missing-field-initializers' }
    & $compiler @flags @extra (Join-Path $repo $sources[$name]) '-ldl' '-lm' '-lnativewindow' '-o' (Join-Path $Output $name)
    if ($LASTEXITCODE) { throw "Failed to compile $name" }
}
$icd = Join-Path $MesaBuild 'src\amd\vulkan\libvulkan_radeon.so'
Copy-Item -LiteralPath $icd -Destination (Join-Path $Output 'icd.so')
$package = Join-Path $Output 'package'
New-Item -ItemType Directory -Path $package -Force | Out-Null
& (Join-Path $bin 'llvm-strip.exe') '--strip-unneeded' '-o' (Join-Path $package 'vulkan.quasar.so') $icd
if ($LASTEXITCODE) { throw 'ICD strip failed' }
$meta = [ordered]@{
    schemaVersion=1; name='Quasar940-P71f-0017'; description='Quasar 0001-0017: p71e memory policy with RMILAYOUT preserved. 32-bit game FPS not yet tested.'
    author='Quasar'; packageVersion='1'; vendor='Samsung'; driverVersion='Mesa 26.3.0-devel'; minApi=34; libraryName='vulkan.quasar.so'
}
$meta | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $package 'meta.json') -Encoding utf8
$zip = Join-Path $Output 'quasar940-p71f-0017.zip'
Compress-Archive -LiteralPath (Join-Path $package 'meta.json'),(Join-Path $package 'vulkan.quasar.so') -DestinationPath $zip -Force
$inputs = @($compiler,(Join-Path $bin 'clang.exe'),$PSCommandPath,(Join-Path $MesaSource 'include\vulkan\vulkan_core.h'))
$inputs += $sources.Values | ForEach-Object { Join-Path $repo $_ }
$inputs += @('radv_device.c','radv_device_memory.c','radv_android.c','radv_physical_device.c','radv_physical_device.h') | ForEach-Object { Join-Path $MesaSource "src\amd\vulkan\$_" }
$outputs = @('opaque-probe','memory-audit','ahb-probe','icd.so','package\vulkan.quasar.so','quasar940-p71f-0017.zip')
[ordered]@{
    mesa_commit=(& git -C $MesaSource rev-parse HEAD).Trim(); mesa_version=(Get-Content (Join-Path $MesaSource 'VERSION') -Raw).Trim()
    compiler_version=(& $compiler --version | Out-String).Trim(); flags=$flags
    inputs=@($inputs | ForEach-Object { @{path=$_; sha256=(Get-FileHash -LiteralPath $_).Hash.ToLowerInvariant()} })
    outputs=@($outputs | ForEach-Object { @{path=$_; sha256=(Get-FileHash -LiteralPath (Join-Path $Output $_)).Hash.ToLowerInvariant()} })
} | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $Output 'build-manifest.json') -Encoding utf8
Write-Output "Built P71f probes and package: $Output"
