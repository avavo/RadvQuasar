param(
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [Parameter(Mandatory=$true)][string]$GlslangDirectory,
    [string]$Python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe",
    [string]$PythonPackages,
    [string]$Ninja,
    [string]$Ndk = "$env:USERPROFILE/android-ndk-r29",
    [switch]$ThinLto,
    [switch]$NoThinLto,
    [switch]$GenerateProfile,
    [string]$ProfileData,
    [string]$SourceProfile = "$PSScriptRoot/../radv-integration/vendored-mesa-v049ah/source.json",
    [ValidateSet('default','release','re9-debug','re9-perf')][string]$BuildVariant = 'default',
    [ValidateRange(1,16)][int]$Jobs = 6
)
$ErrorActionPreference = 'Stop'
if ($ThinLto -and $NoThinLto) { throw 'Select either ThinLto or NoThinLto' }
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
if ($BuildVariant -ne 'default') {
    $variant = $profile.build_variants.$BuildVariant
    if (!$variant) { throw "Source profile has no build variant: $BuildVariant" }
    $arguments.BuildType = $variant.buildtype
    $arguments.CDefinitions = @($variant.c_definitions)
}
if ($PythonPackages) { $arguments.PythonPackages = $PythonPackages }
if ($Ninja) { $arguments.Ninja = $Ninja }
$useThinLto = $ThinLto -or (($BuildVariant -in @('release', 're9-perf')) -and !$NoThinLto)
if ($useThinLto) { $arguments.ThinLto = $true }
if ($GenerateProfile) { $arguments.GenerateProfile = $true }
if ($ProfileData) { $arguments.ProfileData = $ProfileData }
& "$PSScriptRoot/build-radv-android.ps1" @arguments
