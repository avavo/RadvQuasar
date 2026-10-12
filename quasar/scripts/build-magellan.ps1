param(
    [Parameter(Mandatory=$true)][string]$SourceDirectory,
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [Parameter(Mandatory=$true)][string]$GlslangDirectory,
    [Parameter(Mandatory=$true)][string]$PythonPackages,
    [string]$Ndk = "$env:USERPROFILE/android-ndk-r29",
    [string]$Python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe",
    [string]$Ninja,
    [ValidateRange(1,16)][int]$Jobs = 4,
    [switch]$ApplyProfile
)
$ErrorActionPreference = 'Stop'
$module = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (Test-Path -LiteralPath $OutputDirectory) { throw 'Choose a fresh build output directory' }
$verification = [IO.Path]::GetFullPath($OutputDirectory) + '-source.json'
if ($ApplyProfile) {
    & $Python (Join-Path $PSScriptRoot 'apply-magellan-profile.py') $SourceDirectory $verification
} else {
    & $Python (Join-Path $PSScriptRoot 'verify-mesa-series.py') $SourceDirectory $verification --profile magellan
}
if ($LASTEXITCODE) { throw 'MAGELLAN source verification failed' }
$arguments = @{
    SourceDirectory=$SourceDirectory; OutputDirectory=$OutputDirectory
    GlslangDirectory=$GlslangDirectory; PythonPackages=$PythonPackages
    Ndk=$Ndk; Python=$Python; QuasarSourceDirectory=$module; Jobs=$Jobs
}
if ($Ninja) { $arguments.Ninja=$Ninja }
& (Join-Path $PSScriptRoot 'build-radv-android.ps1') @arguments
if ($LASTEXITCODE) { throw 'MAGELLAN build failed' }
$strip = Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-strip.exe'
& $strip --strip-unneeded (Join-Path $OutputDirectory 'src/amd/vulkan/libvulkan_radeon.so') -o (Join-Path $OutputDirectory 'vulkan.quasar.so')
if ($LASTEXITCODE) { throw 'MAGELLAN stripping failed' }
Copy-Item -LiteralPath $verification -Destination (Join-Path $OutputDirectory 'source-replay.json')
Write-Output "magellan_build=PASS output=$OutputDirectory"
