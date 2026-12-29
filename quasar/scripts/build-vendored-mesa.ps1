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
    [switch]$NoPgo,
    [switch]$PortableProfile,
    [string]$ProfileData,
    [string]$SourceProfile = "$PSScriptRoot/../radv-integration/vendored-mesa-v058-r14/source.json",
    [ValidateSet('default','release','re9-debug','re9-perf')][string]$BuildVariant = 'default',
    [ValidateRange(1,16)][int]$Jobs = 6
)
$ErrorActionPreference = 'Stop'
if ($ThinLto -and $NoThinLto) { throw 'Select either ThinLto or NoThinLto' }
if ($NoPgo -and ($GenerateProfile -or $ProfileData -or $PortableProfile)) { throw 'NoPgo cannot be combined with a profile' }
if ($PortableProfile -and !$ProfileData) { throw 'PortableProfile requires ProfileData' }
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
$training = $null
$useThinLto = $ThinLto -or (($BuildVariant -in @('release', 're9-perf')) -and !$NoThinLto)
if ($useThinLto) { $arguments.ThinLto = $true }
if ($useThinLto -and !$NoPgo -and !$GenerateProfile -and !$ProfileData -and
    $BuildVariant -in @('release','re9-perf')) {
    $ProfileData = Join-Path $repo 'quasar/pgo/940/quasar-940.profdata'
    $PortableProfile = $true
    $report = Join-Path $repo 'quasar/pgo/940/training.json'
    & $Python "$PSScriptRoot/verify-pgo-training.py" --profile $ProfileData --report $report --source-profile $profilePath
    if ($LASTEXITCODE) { throw 'The bundled PGO profile or its source compatibility record is invalid' }
    $training = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
}
if ($GenerateProfile) { $arguments.GenerateProfile = $true }
if ($ProfileData) { $arguments.ProfileData = $ProfileData }
if ($PortableProfile) { $arguments.PortableProfile = $true }
& "$PSScriptRoot/build-radv-android.ps1" @arguments

if ($training) {
    $manifestPath = Join-Path $OutputDirectory 'quasar-radv-build-manifest.json'
    $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    $reused = $training.sourceProfileSha256 -ne $manifest.sourceProfileSha256
    $manifest | Add-Member -NotePropertyName pgoReused -NotePropertyValue $reused
    $manifest | Add-Member -NotePropertyName pgoTrainingSourceProfileSha256 -NotePropertyValue $training.sourceProfileSha256
    $manifest | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $manifestPath -Encoding utf8
}
