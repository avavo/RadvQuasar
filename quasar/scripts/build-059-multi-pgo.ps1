param(
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [Parameter(Mandatory=$true)][string]$GlslangDirectory,
    [string]$Python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe",
    [string]$PythonPackages,
    [string]$Ninja,
    [string]$Ndk = "$env:USERPROFILE/android-ndk-r29",
    [ValidateRange(1,16)][int]$Jobs = 6
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot/../..").Path
$profile = Join-Path $repo 'quasar/radv-integration/vendored-mesa-v059-qas07/source.json'
$pgo = Join-Path $repo 'quasar/pgo/combined-540-940/quasar-540-940.profdata'
$record = Get-Content -LiteralPath (Join-Path $repo 'quasar/pgo/combined-540-940/merge.json') -Raw | ConvertFrom-Json
if ((Get-FileHash -LiteralPath $pgo -Algorithm SHA256).Hash.ToLowerInvariant() -ne $record.profileSha256) {
    throw 'Combined PGO profile does not match its merge record'
}
& $Python "$PSScriptRoot/mesa-source.py" --profile $profile
if ($LASTEXITCODE) { throw 'Source identity verification failed' }
$identity = Get-Content -LiteralPath $profile -Raw | ConvertFrom-Json
$arguments = @{
    SourceDirectory = Join-Path $repo 'mesa'
    QuasarSourceDirectory = Join-Path $repo 'quasar'
    OutputDirectory = $OutputDirectory
    GlslangDirectory = $GlslangDirectory
    Python = $Python
    Ndk = $Ndk
    Jobs = $Jobs
    SourceProfile = $profile
    ExpectedCommit = $identity.base
    ExpectedMesaVersion = $identity.mesa_version
    RadvBuildId = $identity.radv_build_id_override
    BuildType = 'release'
    ThinLto = $true
    PortableProfile = $true
    ProfileData = $pgo
}
if ($PythonPackages) { $arguments.PythonPackages = $PythonPackages }
if ($Ninja) { $arguments.Ninja = $Ninja }
& "$PSScriptRoot/build-radv-android.ps1" @arguments
