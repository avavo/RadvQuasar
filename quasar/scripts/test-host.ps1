param(
    [string]$Ndk = "$env:LOCALAPPDATA\Android\Sdk\ndk\27.0.12077973",
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$output = Join-Path $projectRoot 'build-host-tests'
$null = New-Item -ItemType Directory -Force -Path $output
$bin = Join-Path $Ndk 'toolchains\llvm\prebuilt\windows-x86_64\bin'
$objects = @()
foreach ($source in @('sgpu_layout', 'xclipse_profile')) {
    $object = Join-Path $output "$source.obj"
    & "$bin\clang.exe" --target=x86_64-pc-windows-msvc -ffreestanding -fno-stack-protector -O2 -Wall -Wextra -Werror -c "-I$projectRoot\include" "-I$projectRoot\tests\freestanding" (Join-Path $projectRoot "src\$source.c") -o $object
    if ($LASTEXITCODE) { throw "Host compile failed: $source" }
    $objects += $object
}
$dll = Join-Path $output 'sgpu-portable-tests.dll'
& "$bin\ld.lld.exe" -flavor link /machine:x64 /dll /noentry /nodefaultlib "/out:$dll" /export:sgpu_memory_layout /export:xclipse_profile_xclipse940 /export:xclipse_profile_default_for_ids /export:xclipse_profile_for_drm @objects
if ($LASTEXITCODE) { throw 'Host test DLL link failed' }
& $Python (Join-Path $projectRoot 'tests\portable_host.py') $dll
if ($LASTEXITCODE) { throw 'Host tests failed' }
& $Python (Join-Path $projectRoot 'tests\test_legacy_import.py')
if ($LASTEXITCODE) { throw 'Legacy binary audit failed' }
