param(
    [Parameter(Mandatory=$true)][string]$SourceDirectory,
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [Parameter(Mandatory=$true)][string]$GlslangDirectory,
    [string]$GlslangArchive,
    [string]$QuasarSourceDirectory,
    [switch]$ApplyQuasarOverlay,
    [string]$Ndk = "$env:USERPROFILE/android-ndk-r29",
    [string]$Python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe",
    [string]$PythonPackages,
    [string]$Ninja,
    [ValidateRange(1,16)][int]$Jobs = 6,
    [string]$ExpectedCommit = 'e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35',
    [string]$ExpectedMesaVersion = '26.3.0-devel',
    [string]$ExpectedGlslangSha256 = '82BF434E69B9BB4829DE7E2B4BC2C5E7A7861E53D66CF75E5CC70F5F694A8D9B'
)

& (Join-Path $PSScriptRoot 'build-radv-android.ps1') @PSBoundParameters
