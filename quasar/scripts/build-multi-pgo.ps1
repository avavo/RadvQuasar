param(
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [Parameter(Mandatory=$true)][string]$GlslangDirectory,
    [string]$Python = "python",
    [string]$PythonPackages,
    [string]$Ninja,
    [string]$Ndk = "$env:USERPROFILE/android-ndk-r29",
    [ValidateRange(1,16)][int]$Jobs = 6
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot/../..").Path
& $Python "$PSScriptRoot/merge-pgo-540-940.py" --verify
if ($LASTEXITCODE) { throw 'Combined PGO verification failed' }
$arguments = @{
    OutputDirectory = $OutputDirectory
    GlslangDirectory = $GlslangDirectory
    Python = $Python
    Ndk = $Ndk
    Jobs = $Jobs
    ProfileData = Join-Path $repo 'quasar/pgo/combined-540-940/quasar-540-940.profdata'
    PortableProfile = $true
    ThinLto = $true
    BuildVariant = 'release'
}
if ($PythonPackages) { $arguments.PythonPackages = $PythonPackages }
if ($Ninja) { $arguments.Ninja = $Ninja }
& "$PSScriptRoot/build-vendored-mesa.ps1" @arguments
if ($LASTEXITCODE) { throw 'Combined PGO build failed' }
$manifestPath = Join-Path $OutputDirectory 'quasar-radv-build-manifest.json'
$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
$manifest | Add-Member -NotePropertyName pgoTargetGpus -NotePropertyValue @('Xclipse 540', 'Xclipse 940') -Force
$manifest | Add-Member -NotePropertyName pgoMergeRecord -NotePropertyValue 'quasar/pgo/combined-540-940/merge.json' -Force
$manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifestPath -Encoding utf8