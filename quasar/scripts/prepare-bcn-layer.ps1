param(
    [Parameter(Mandatory=$true)][string]$SourceRepository,
    [Parameter(Mandatory=$true)][string]$Output,
    [switch]$ExperimentalHardening
)
$ErrorActionPreference='Stop'
if (Test-Path -LiteralPath $Output) { throw 'Refusing to overwrite a source tree' }
$repo=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
& git clone --no-checkout -- $SourceRepository $Output
if ($LASTEXITCODE) { throw 'BCn clone failed' }
& git -C $Output checkout --detach 20a34110a47db879aba7a5aa6d08604259f8287a
if ($LASTEXITCODE) { throw 'Pinned BCn checkout failed' }
$patches=@('0001-native-s3tc-radv.patch')
if ($ExperimentalHardening) { $patches += '0002-bcn-hardening.patch' }
foreach ($patch in $patches) {
    $path=Join-Path $repo "packages/bcn-layer/$patch"
    & git -C $Output apply --check -- $path
    if ($LASTEXITCODE) { throw "BCn replay check failed: $patch" }
    & git -C $Output apply -- $path
    if ($LASTEXITCODE) { throw "BCn replay failed: $patch" }
}
Write-Output "bcn_replay=PASS base=20a3411 patches=$($patches.Count) experimental=$($ExperimentalHardening.IsPresent) output=$Output"
