param(
    [Parameter(Mandatory)][string]$DriverSo,
    [Parameter(Mandatory)][string]$Replay,
    [Parameter(Mandatory)][string]$Output,
    [ValidateSet('astc1','perf6-r1','perf6-r2','cuphead-upload1','cuphead-upload2','cuphead-draw1','rollback29','perf-restored','extensions1','extensions2','extensions3','extensions250')][string]$Variant='perf-restored',
    [string]$Strip='C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-strip.exe'
)
$ErrorActionPreference='Stop'
$repo=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (Test-Path -LiteralPath $Output) { throw 'Refusing to overwrite an output' }
$record=Get-Content -LiteralPath $Replay -Raw | ConvertFrom-Json
$patchCount=switch ($Variant) { 'astc1' {32} 'perf6-r1' {38} 'perf6-r2' {39} 'cuphead-upload1' {40} 'cuphead-upload2' {40} 'cuphead-draw1' {40} 'rollback29' {29} 'perf-restored' {36} 'extensions1' {37} 'extensions2' {38} 'extensions3' {39} 'extensions250' {41} }
if ($record.status -ne 'PASS' -or $record.series.Count -ne $patchCount -or $record.base -ne 'e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35') { throw "Require exact $patchCount-patch replay" }
if ($Variant -eq 'cuphead-upload1' -and ($record.production_series.Count -ne 39 -or $record.diagnostic_addon -ne 'cuphead-upload-20261006/upload-capture.patch')) { throw 'Require pinned Cuphead upload addon on production39' }
if ($Variant -eq 'cuphead-upload2' -and ($record.production_series.Count -ne 39 -or $record.diagnostic_addon -ne 'cuphead-upload-20261006/upload-state.patch')) { throw 'Require pinned Cuphead upload-state addon on production39' }
if ($Variant -eq 'cuphead-draw1' -and ($record.production_series.Count -ne 39 -or $record.diagnostic_addon -ne 'cuphead-upload-20261006/draw-capture.patch')) { throw 'Require pinned Cuphead draw capture on production39' }
if ($Variant -eq 'rollback29') {
    if ($record.diagnostic_addon -or
        ($record.series | Where-Object { $_ -match '/003[0-9]-|cuphead-upload|memsync-diag' }) -or
        $record.series[28] -ne 'prefetch-20261005/0029-xclipse940-no-cp-dma-prefetch.patch') { throw 'Require exact rollback29 profile without recent experiments or diagnostics' }
}
if ($Variant -eq 'perf-restored') {
    $profile=Get-Content -LiteralPath (Join-Path $repo 'quasar/radv-integration/mesa-26.3-devel/active-profile.json') -Raw | ConvertFrom-Json
    $expectedNumbers=@(1..29) + @(33..39)
    $actualNumbers=@($record.series | ForEach-Object { [int]([IO.Path]::GetFileName($_).Substring(0,4)) })
    if ($profile.name -ne 'perf-restored' -or $record.profile -ne 'perf-restored' -or
        $record.diagnostic_addon -or ($actualNumbers -join ',') -ne ($expectedNumbers -join ',') -or
        $record.series[35] -ne 'wrapper-device-name-20261006/0039-xclipse940-wrapper-device-name.patch') { throw 'Require exact perf-restored profile: 0001-0029 plus 0033-0039, no BCn/ASTC or diagnostics' }
}
if ($Variant -eq 'extensions1') {
    $expectedNumbers=@(1..29) + @(33..40)
    $actualNumbers=@($record.series | ForEach-Object { [int]([IO.Path]::GetFileName($_).Substring(0,4)) })
    if ($record.profile -ne 'extensions1' -or $record.diagnostic_addon -or
        ($actualNumbers -join ',') -ne ($expectedNumbers -join ',') -or
        ($record.disabled_patches -join ',') -ne '30,31,32' -or
        $record.series[36] -ne 'extensions-debug-marker-20261006/0040-xclipse940-debug-marker.patch') { throw 'Require exact extensions1 profile: perf-restored plus debug-marker 0040, no BCn/ASTC or diagnostics' }
}
if ($Variant -eq 'extensions2') {
    $expectedNumbers=@(1..29) + @(33..41)
    $actualNumbers=@($record.series | ForEach-Object { [int]([IO.Path]::GetFileName($_).Substring(0,4)) })
    if ($record.profile -ne 'extensions2' -or $record.diagnostic_addon -or
        ($actualNumbers -join ',') -ne ($expectedNumbers -join ',') -or
        ($record.disabled_patches -join ',') -ne '30,31,32' -or
        $record.series[36] -ne 'extensions-debug-marker-20261006/0040-xclipse940-debug-marker.patch' -or
        $record.series[37] -ne 'extensions-pipeline-properties-20261006/0041-xclipse940-pipeline-properties.patch') { throw 'Require exact extensions2 profile: perf-restored plus 0040/0041, no BCn/ASTC or diagnostics' }
}
if ($Variant -eq 'extensions3') {
    $expectedNumbers=@(1..29) + @(33..42)
    $actualNumbers=@($record.series | ForEach-Object { [int]([IO.Path]::GetFileName($_).Substring(0,4)) })
    if ($record.profile -ne 'extensions3' -or $record.diagnostic_addon -or
        ($actualNumbers -join ',') -ne ($expectedNumbers -join ',') -or
        ($record.disabled_patches -join ',') -ne '30,31,32' -or
        $record.series[36] -ne 'extensions-debug-marker-20261006/0040-xclipse940-debug-marker.patch' -or
        $record.series[37] -ne 'extensions-pipeline-properties-20261006/0041-xclipse940-pipeline-properties.patch' -or
        $record.series[38] -ne 'extensions-barycentric-20261006/0042-xclipse940-nv-barycentric-alias.patch') { throw 'Require exact extensions3 profile: perf-restored plus 0040-0042, no BCn/ASTC or diagnostics' }
}
if ($Variant -eq 'extensions250') {
    $expectedNumbers=@(1..29) + @(33..44)
    $actualNumbers=@($record.series | ForEach-Object { [int]([IO.Path]::GetFileName($_).Substring(0,4)) })
    if ($record.profile -ne 'extensions250' -or $record.diagnostic_addon -or
        ($actualNumbers -join ',') -ne ($expectedNumbers -join ',') -or
        ($record.disabled_patches -join ',') -ne '30,31,32' -or
        $record.series[38] -ne 'extensions-barycentric-20261006/0042-xclipse940-nv-barycentric-alias.patch' -or
        $record.series[39] -ne 'extensions-memory-20261006/0043-xclipse940-memory-descriptor-extensions.patch' -or
        $record.series[40] -ne 'extensions-batch250-20261006/0044-xclipse940-extensions-batch250.patch') { throw 'Require exact extensions250 profile: perf-restored plus 0040-0044, no BCn/ASTC or diagnostics' }
}
if ($Variant -in @('extensions1','extensions2','extensions3','extensions250')) {
    if ($record.tracked_build_input_coverage -ne 'PASS') { throw 'Require tracked build-input coverage for extension candidates' }
    foreach ($patch in $record.series) {
        $patchPath=Join-Path (Join-Path $repo 'quasar/radv-integration/mesa-26.3-devel') $patch
        $expectedHash=$record.patch_sha256.PSObject.Properties[$patch].Value
        if (!$expectedHash -or $expectedHash -ne (Get-FileHash -LiteralPath $patchPath -Algorithm SHA256).Hash.ToLowerInvariant()) { throw 'Replay patch hash differs from current versioned extension series' }
    }
    if ($Variant -in @('extensions2','extensions3','extensions250') -and !$record.files_lf_sha256.PSObject.Properties['src/amd/vulkan/radv_pipeline.h']) { throw 'Require pipeline identifier header in extension replay' }
}
$raw=[IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $DriverSo).Path)
if ($raw.Length -lt 20 -or $raw[0] -ne 127 -or $raw[1] -ne 69 -or $raw[2] -ne 76 -or $raw[3] -ne 70 -or $raw[4] -ne 2 -or $raw[5] -ne 1 -or $raw[16] -ne 3 -or $raw[17] -ne 0 -or $raw[18] -ne 183 -or $raw[19] -ne 0) { throw 'Require ELF64 AArch64 shared object' }
$pkg=Join-Path $Output 'package'
New-Item -ItemType Directory -Path $pkg | Out-Null
Copy-Item -LiteralPath $DriverSo -Destination (Join-Path $pkg 'vulkan.quasar.so')
& $Strip '--strip-unneeded' (Join-Path $pkg 'vulkan.quasar.so')
if ($LASTEXITCODE) { throw 'Strip failed' }
Copy-Item -LiteralPath (Join-Path $repo "packages/quasar940-adrenotools/$Variant/meta.json") -Destination $pkg
if ($Variant -in @('rollback29','perf-restored','extensions1','extensions2','extensions3','extensions250')) {
    Copy-Item -LiteralPath (Join-Path $repo 'LICENSE') -Destination (Join-Path $pkg 'LICENSE.txt')
} else {
    Copy-Item -LiteralPath (Join-Path $repo 'quasar/radv-integration/mesa-26.3-devel/bcn-astc-20261005/LICENSE-astc.txt') -Destination $pkg
}
$zipName="AMD_RADV_Quasar_v0.2.5_$Variant.zip"
$zip=Join-Path $Output $zipName
Compress-Archive -Path (Join-Path $pkg '*') -DestinationPath $zip -CompressionLevel Optimal
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive=[IO.Compression.ZipFile]::OpenRead([IO.Path]::GetFullPath($zip))
try {
    if ($archive.Entries.Count -ne 3) { throw 'Unexpected archive contents' }
    foreach ($entry in $archive.Entries) {
        $stream=$entry.Open()
        $sha=[Security.Cryptography.SHA256]::Create()
        try { $hash=[BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','').ToLowerInvariant() }
        finally { $stream.Dispose(); $sha.Dispose() }
        $local=Join-Path $pkg $entry.FullName
        if ($hash -ne (Get-FileHash -LiteralPath $local).Hash.ToLowerInvariant()) { throw 'Archive bytes differ' }
    }
} finally { $archive.Dispose() }
[ordered]@{schema_version=1; package=$Variant; patches=$patchCount; gpu_tested=$false; native_astc_default=$false; hang_wait_default=1;
    artifacts=@($zipName,'package/vulkan.quasar.so' | ForEach-Object {
        $p=Join-Path $Output $_; [ordered]@{path=$_; bytes=(Get-Item -LiteralPath $p).Length; sha256=(Get-FileHash -LiteralPath $p).Hash.ToLowerInvariant()}
    })} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $Output 'package-manifest.json') -Encoding utf8
if ($Variant -eq 'astc1') {
    Write-Output "astc_package=PASS gpu_tested=0 zip=$zip"
} else {
    Write-Output "quasar_package=PASS variant=$Variant gpu_tested=0 zip=$zip"
}
