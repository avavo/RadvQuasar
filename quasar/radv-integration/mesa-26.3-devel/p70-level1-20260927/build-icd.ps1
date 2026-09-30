# Incremental ICD build from C:\Users\marik\qbuild\mesa (Level 1 fixes).
#   build-icd.ps1 -Name p70a
param([Parameter(Mandatory)][string]$Name, [int]$Jobs = 8)
$ErrorActionPreference = 'Continue'
$Root = 'C:\Users\marik\qbuild'
$build = "$Root\build"; $out = "$Root\out"
$bin = "$Root\android-ndk-r29\toolchains\llvm\prebuilt\windows-x86_64\bin"
$Python = "$env:USERPROFILE\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
$env:PYTHONPATH = "$Root\pydeps"
# ninja and glslangValidator must be on PATH too: a meson reconfigure (e.g. after installing Git)
# looks them up there.
$env:PATH = "$Root\pydeps\bin;$Root\glslang\bin;" + (Split-Path $Python) + ';' + $env:PATH
# Log first, filter afterwards: piping into Select-Object -First stops ninja once a reconfigure has
# printed 20 "-Werror=..." lines.
& "$Root\pydeps\bin\ninja.exe" -C $build 'src/amd/vulkan/libvulkan_radeon.so' -j $Jobs > "$out\build-$Name.log" 2>&1
$rc = $LASTEXITCODE
Select-String -Path "$out\build-$Name.log" -Pattern 'FAILED|error:|ERROR:' -CaseSensitive | Select-Object -First 20
if ($rc) { throw "ninja failed for $Name (see $out\build-$Name.log)" }
$so = "$build\src\amd\vulkan\libvulkan_radeon.so"
$hdr = (& "$bin\llvm-readelf.exe" -h $so) -join "`n"
if ($hdr -notmatch 'Machine:\s+AArch64') { throw 'not an AArch64 shared object' }
Copy-Item $so "$out\icd_$Name.so" -Force
"icd_$Name.so " + (Get-FileHash "$out\icd_$Name.so").Hash
