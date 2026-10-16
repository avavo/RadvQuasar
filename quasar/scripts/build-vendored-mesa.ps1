param(
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [Parameter(Mandatory=$true)][string]$GlslangDirectory,
    [string]$Python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe",
    [string]$PythonPackages,
    [string]$Ninja,
    [string]$Ndk = "$env:USERPROFILE/android-ndk-r29",
    [string]$SourceProfile = "$PSScriptRoot/../radv-integration/vendored-mesa-memory-throughput-20261016/source.json",
    [ValidateRange(1,16)][int]$Jobs = 6
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot/../..").Path
& $Python "$PSScriptRoot/mesa-source.py" --profile $SourceProfile
if ($LASTEXITCODE) { throw 'Vendored source identity check failed' }
$profilePath = (Resolve-Path -LiteralPath $SourceProfile).Path
$profile = Get-Content -LiteralPath $profilePath -Raw | ConvertFrom-Json
$arguments = @{
    SourceDirectory = Join-Path $repo 'mesa'
    QuasarSourceDirectory = Join-Path $repo 'quasar'
    OutputDirectory = $OutputDirectory
    GlslangDirectory = $GlslangDirectory
    Python = $Python
    Ndk = $Ndk
    Jobs = $Jobs
    SourceProfile = $profilePath
    ExpectedCommit = $profile.base
    ExpectedMesaVersion = $profile.mesa_version
    RadvBuildId = $profile.radv_build_id_override
}
if ($PythonPackages) { $arguments.PythonPackages = $PythonPackages }
if ($Ninja) { $arguments.Ninja = $Ninja }
& "$PSScriptRoot/build-radv-android.ps1" @arguments
