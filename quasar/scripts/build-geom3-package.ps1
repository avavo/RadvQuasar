[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$DriverSo,
    [Parameter(Mandatory)][string]$LayerBuild,
    [Parameter(Mandatory)][string]$LayerSource,
    [Parameter(Mandatory)][string]$Output
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$metadataDir = Join-Path $repo 'packages/quasar940-adrenotools/geom3'
$driver = (Resolve-Path -LiteralPath $DriverSo).Path
$layer = (Resolve-Path -LiteralPath (Join-Path $LayerBuild 'libbcn_layer.so')).Path
$manifest = (Resolve-Path -LiteralPath (Join-Path $LayerBuild 'libbcn_layer.json')).Path
$license = (Resolve-Path -LiteralPath (Join-Path $LayerSource 'LICENSE')).Path
$outDir = [System.IO.Path]::GetFullPath($Output)
if (Test-Path -LiteralPath $outDir) { throw "Refusing existing output: $outDir" }

function Assert-Aarch64Elf([string]$Path) {
    $stream = [System.IO.File]::OpenRead($Path)
    try {
        $header = [byte[]]::new(20)
        if ($stream.Read($header, 0, 20) -ne 20 -or
            $header[0] -ne 0x7f -or $header[1] -ne 0x45 -or
            $header[2] -ne 0x4c -or $header[3] -ne 0x46 -or
            $header[4] -ne 2 -or $header[5] -ne 1 -or
            $header[16] -ne 3 -or $header[17] -ne 0 -or
            $header[18] -ne 0xb7 -or $header[19] -ne 0) {
            throw "Not an ELF64 little-endian AArch64 shared library: $Path"
        }
    } finally { $stream.Dispose() }
}

Assert-Aarch64Elf $driver
Assert-Aarch64Elf $layer
$driverHash = (Get-FileHash -LiteralPath $driver -Algorithm SHA256).Hash.ToLowerInvariant()
# This variant deliberately reuses the reviewed geom2 ICD, not a renamed older driver.
if ($driverHash -ne 'bf7e115d4cf45884f66fb4853762aaf368861102fe5f6a92375b2c5fea9417ff') {
    throw 'Input ICD is not the reviewed geom2 build; create a separately documented variant.'
}
$layerHash = (Get-FileHash -LiteralPath $layer -Algorithm SHA256).Hash.ToLowerInvariant()
if ($layerHash -ne 'c98f74d359ae751ca1fcdf828a0d4269e732508819764b32480225759421de46') {
    throw 'Input layer is not the geom3 candidate exercised by the revised state fixture.'
}
$meta = Get-Content -LiteralPath (Join-Path $metadataDir 'meta.json') -Raw | ConvertFrom-Json
if ($meta.packageVersion -ne 'Quasar-v0.2.5-geom3' -or
    $meta.libraryName -ne 'vulkan.quasar.so' -or $meta.minApi -ne 34) {
    throw 'Unexpected geom3 metadata.'
}
$layerMeta = Get-Content -LiteralPath $manifest -Raw | ConvertFrom-Json
if ($layerMeta.layer.name -ne 'VK_LAYER_BCN_BCnLayer' -or
    $layerMeta.layer.library_path -ne './libbcn_layer.so' -or
    $layerMeta.layer.enable_environment.ENABLE_BCN_COMPUTE -ne '1' -or
    $layerMeta.layer.disable_environment.DISABLE_BCN_COMPUTE -ne '1') {
    throw 'Layer manifest must select the companion library explicitly and remain opt-in.'
}

$package = Join-Path $outDir 'package'
$bcn = Join-Path $package 'bcn'
New-Item -ItemType Directory -Path $bcn | Out-Null
$inputs = [ordered]@{
    'meta.json' = Join-Path $metadataDir 'meta.json'
    'vulkan.quasar.so' = $driver
    'README.md' = Join-Path $metadataDir 'README.md'
    'activation-ludashi.txt' = Join-Path $metadataDir 'activation-ludashi.txt'
    'bcn/libbcn_layer.so' = $layer
    'bcn/libbcn_layer.json' = $manifest
    'bcn/LICENSE' = $license
    'bcn/LICENSE-decoder-shaders.txt' = Join-Path $metadataDir 'LICENSE-decoder-shaders.txt'
}
foreach ($entry in $inputs.GetEnumerator()) {
    Copy-Item -LiteralPath $entry.Value -Destination (Join-Path $package $entry.Key)
}
$zipPath = Join-Path $outDir 'AMD_RADV_Quasar_v0.2.5_geom3.zip'
Compress-Archive -Path (Join-Path $package '*') -DestinationPath $zipPath -CompressionLevel Optimal
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [System.IO.Compression.ZipFile]::OpenRead($zipPath)
$contents = @()
try {
    $files = @($zip.Entries | Where-Object { $_.Name -ne '' })
    if ($files.Count -ne $inputs.Count) { throw 'Unexpected archive entry count.' }
    foreach ($entry in $inputs.GetEnumerator()) {
        $packed = @($files | Where-Object { $_.FullName.Replace('\', '/') -eq $entry.Key })
        if ($packed.Count -ne 1) { throw "Missing/duplicate ZIP entry: $($entry.Key)" }
        $stream = $packed[0].Open()
        $sha = [System.Security.Cryptography.SHA256]::Create()
        try { $hash = [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-', '').ToLowerInvariant() }
        finally { $sha.Dispose(); $stream.Dispose() }
        $expected = (Get-FileHash -LiteralPath $entry.Value -Algorithm SHA256).Hash.ToLowerInvariant()
        if ($hash -ne $expected) { throw "ZIP bytes differ: $($entry.Key)" }
        $contents += [ordered]@{ path = $entry.Key; bytes = $packed[0].Length; sha256 = $hash }
    }
} finally { $zip.Dispose() }
$record = [ordered]@{
    schema_version = 1
    package = 'Quasar-v0.2.5-geom3'
    kind = 'experimental-opt-in-bcn-companion'
    icd_unchanged_from_geom2 = $true
    activation_automatic = $false
    package_integrity = 'PASS'
    gpu_validation = 'Separate evidence required; package checks are not GPU tests.'
    layer_inputs = 'leegao/bcn_layer 20a34110a47db879aba7a5aa6d08604259f8287a + 0001 + 0002'
    zip_sha256 = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
    files = $contents
}
$recordJson = $record | ConvertTo-Json -Depth 6
[System.IO.File]::WriteAllText((Join-Path $outDir 'package-integrity.json'), $recordJson + "`n", [System.Text.UTF8Encoding]::new($false))
Write-Output "geom3_package=PASS files=$($inputs.Count) activation_automatic=0 gpu_tested=0 output=$zipPath"
