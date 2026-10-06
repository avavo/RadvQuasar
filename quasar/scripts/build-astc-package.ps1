param(
    [Parameter(Mandatory)][string]$DriverSo,
    [Parameter(Mandatory)][string]$Replay,
    [Parameter(Mandatory)][string]$Output,
    [string]$Strip='C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-strip.exe'
)
$ErrorActionPreference='Stop'
$repo=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (Test-Path -LiteralPath $Output) { throw 'Refusing to overwrite an output' }
$record=Get-Content -LiteralPath $Replay -Raw | ConvertFrom-Json
if ($record.status -ne 'PASS' -or $record.series.Count -ne 32 -or $record.base -ne 'e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35') { throw 'Require exact 32-patch replay' }
$raw=[IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $DriverSo).Path)
if ($raw.Length -lt 20 -or $raw[0] -ne 127 -or $raw[1] -ne 69 -or $raw[2] -ne 76 -or $raw[3] -ne 70 -or $raw[4] -ne 2 -or $raw[5] -ne 1 -or $raw[16] -ne 3 -or $raw[17] -ne 0 -or $raw[18] -ne 183 -or $raw[19] -ne 0) { throw 'Require ELF64 AArch64 shared object' }
$pkg=Join-Path $Output 'package'
New-Item -ItemType Directory -Path $pkg | Out-Null
Copy-Item -LiteralPath $DriverSo -Destination (Join-Path $pkg 'vulkan.quasar.so')
& $Strip '--strip-unneeded' (Join-Path $pkg 'vulkan.quasar.so')
if ($LASTEXITCODE) { throw 'Strip failed' }
Copy-Item -LiteralPath (Join-Path $repo 'packages/quasar940-adrenotools/astc1/meta.json') -Destination $pkg
Copy-Item -LiteralPath (Join-Path $repo 'quasar/radv-integration/mesa-26.3-devel/bcn-astc-20261005/LICENSE-astc.txt') -Destination $pkg
$zip=Join-Path $Output 'AMD_RADV_Quasar_v0.2.5_astc1.zip'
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
[ordered]@{schema_version=1; package='astc1'; patches=32; gpu_tested=$false; native_astc_default=$false; hang_wait_default=1;
    artifacts=@('AMD_RADV_Quasar_v0.2.5_astc1.zip','package/vulkan.quasar.so' | ForEach-Object {
        $p=Join-Path $Output $_; [ordered]@{path=$_; bytes=(Get-Item -LiteralPath $p).Length; sha256=(Get-FileHash -LiteralPath $p).Hash.ToLowerInvariant()}
    })} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $Output 'package-manifest.json') -Encoding utf8
Write-Output "astc_package=PASS gpu_tested=0 zip=$zip"
