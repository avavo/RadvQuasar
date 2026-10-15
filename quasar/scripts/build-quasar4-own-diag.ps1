param(
    [Parameter(Mandatory=$true)][string]$SourceDirectory,
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [Parameter(Mandatory=$true)][string]$GlslangDirectory,
    [Parameter(Mandatory=$true)][string]$PythonPackages,
    [string]$Ndk = "$env:USERPROFILE/android-ndk-r29",
    [string]$Python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe",
    [ValidateRange(1,16)][int]$Jobs = 6,
    [switch]$ApplyProfile
)
$ErrorActionPreference = 'Stop'
$module = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (Test-Path -LiteralPath $OutputDirectory) { throw 'Choose a fresh build directory' }
$profilePath = Join-Path $module 'radv-integration/magellan-quasar4-own-diag/profile.json'
$profile = Get-Content -LiteralPath $profilePath -Raw | ConvertFrom-Json
$verification = [IO.Path]::GetFullPath($OutputDirectory) + '-source.json'
$verifyArguments = @($SourceDirectory, $verification)
if (!$ApplyProfile) { $verifyArguments += '--verify-only' }
& $Python (Join-Path $PSScriptRoot 'prepare-quasar4-own-diag.py') @verifyArguments
if ($LASTEXITCODE) { throw 'Quasar diagnostics source verification failed' }
& (Join-Path $PSScriptRoot 'build-radv-android.ps1') `
    -SourceDirectory $SourceDirectory -OutputDirectory $OutputDirectory `
    -GlslangDirectory $GlslangDirectory -PythonPackages $PythonPackages `
    -Ndk $Ndk -Python $Python -QuasarSourceDirectory $module -Jobs $Jobs `
    -RadvBuildId $profile.radv_build_id_override
if ($LASTEXITCODE) { throw 'Quasar diagnostics Android build failed' }
$strip = Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-strip.exe'
& $strip --strip-unneeded (Join-Path $OutputDirectory 'src/amd/vulkan/libvulkan_radeon.so') -o (Join-Path $OutputDirectory 'vulkan.quasar.so')
if ($LASTEXITCODE) { throw 'Quasar diagnostics strip failed' }
Copy-Item -LiteralPath $verification -Destination (Join-Path $OutputDirectory 'source-replay.json')
Write-Output "quasar_diagnostics_build=PASS output=$OutputDirectory"
