# Incremental ICD build from C:\Users\marik\qbuild\mesa (Level 1 fixes).
#   build-icd.ps1 -Name p70a
param([Parameter(Mandatory)][string]$Name, [int]$Jobs = 8)
$ErrorActionPreference = 'Continue'
$Root = 'C:\Users\marik\qbuild'
$build = "$Root\build"; $out = "$Root\out"
$bin = "$Root\android-ndk-r29\toolchains\llvm\prebuilt\windows-x86_64\bin"
$Python = "$env:USERPROFILE\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
$env:PYTHONPATH = "$Root\pydeps"
$env:PATH = (Split-Path $Python) + ';' + $env:PATH
& "$Root\pydeps\bin\ninja.exe" -C $build 'src/amd/vulkan/libvulkan_radeon.so' -j $Jobs 2>&1 | Tee-Object -FilePath "$out\build-$Name.log" | Select-String -Pattern 'error|FAILED' | Select-Object -First 20
if ($LASTEXITCODE) { throw "ninja failed for $Name (see $out\build-$Name.log)" }
$so = "$build\src\amd\vulkan\libvulkan_radeon.so"
$hdr = (& "$bin\llvm-readelf.exe" -h $so) -join "`n"
if ($hdr -notmatch 'Machine:\s+AArch64') { throw 'not an AArch64 shared object' }
Copy-Item $so "$out\icd_$Name.so" -Force
"icd_$Name.so " + (Get-FileHash "$out\icd_$Name.so").Hash
