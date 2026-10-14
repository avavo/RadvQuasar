param(
    [Parameter(Mandatory)][string]$MesaSource,
    [Parameter(Mandatory)][string]$Output,
    [string]$Ndk = "$env:USERPROFILE/android-ndk-r29",
    [string]$Glslang = "$env:USERPROFILE/tools/glslang-16.6.0/bin/glslangValidator.exe"
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$MesaSource = (Resolve-Path -LiteralPath $MesaSource).Path
if (Test-Path -LiteralPath $Output) { throw 'Choose a fresh output directory' }
$Output = [IO.Path]::GetFullPath($Output)
New-Item -ItemType Directory -Path $Output | Out-Null
$bin = Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64/bin'
& (Join-Path $bin 'aarch64-linux-android34-clang.cmd') '-std=c11' '-O2' '-Wall' '-Wextra' '-Werror' ('-I' + (Join-Path $MesaSource 'include')) (Join-Path $repo 'quasar/tools/vk-video-format-probe.c') '-ldl' '-lm' '-lnativewindow' '-o' (Join-Path $Output 'video-probe')
if ($LASTEXITCODE) { throw 'Video probe compilation failed' }
Push-Location -LiteralPath $repo
try {
    & (Join-Path $bin 'aarch64-linux-android34-clang++.cmd') '-std=c++17' '-O2' '-Wall' '-Wextra' '-Werror' '-static-libstdc++' 'quasar/tools/pvrtc-decode.cpp' 'quasar/third_party/powervr-pvrtc/PVRTDecompress.cpp' '-o' (Join-Path $Output 'pvrtc-decode')
} finally { Pop-Location }
if ($LASTEXITCODE) { throw 'PVRTC utility compilation failed' }
foreach ($name in @('fstri.vert','video-sample.frag')) {
    & $Glslang '--target-env' 'vulkan1.3' '-V' (Join-Path $repo "quasar/tests/graphics/scenes/$name") '-o' (Join-Path $Output "$name.spv")
    if ($LASTEXITCODE) { throw "Shader compilation failed: $name" }
}
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'run-format-p23-device.sh') -Destination (Join-Path $Output 'run.sh')
Copy-Item -LiteralPath (Join-Path $repo 'quasar/third_party/powervr-pvrtc/LICENSE.md') -Destination (Join-Path $Output 'PVRTC-LICENSE.md')
$sources = @('quasar/tools/vk-scenes.c','quasar/tools/vk-video-format-probe.c','quasar/tools/pvrtc-decode.cpp','quasar/tests/graphics/scenes/fstri.vert','quasar/tests/graphics/scenes/video-sample.frag','quasar/scripts/run-format-p23-device.sh','quasar/third_party/powervr-pvrtc/PVRTDecompress.cpp','quasar/third_party/powervr-pvrtc/PVRTDecompress.h','quasar/third_party/powervr-pvrtc/LICENSE.md')
$inputHashes = [ordered]@{}
foreach ($name in $sources) { $inputHashes[$name] = (Get-FileHash -LiteralPath (Join-Path $repo $name)).Hash.ToLowerInvariant() }
$artifactHashes = [ordered]@{}
Get-ChildItem -LiteralPath $Output -File | Sort-Object Name | ForEach-Object { $artifactHashes[$_.Name] = (Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant() }
[ordered]@{android_api=34; ndk='r29'; glslang=$Glslang; source_sha256=$inputHashes; artifacts_sha256=$artifactHashes; gpu_tested=$false} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $Output 'build.json') -Encoding utf8NoBOM
Write-Output "format_p23_probe_build=PASS gpu_tested=0 output=$Output"
