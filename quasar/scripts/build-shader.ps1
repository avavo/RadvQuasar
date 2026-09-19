param([Parameter(Mandatory=$true)][string]$OutputDirectory,
    [string]$Ndk = "$env:LOCALAPPDATA\Android\Sdk\ndk\27.0.12077973")
$ErrorActionPreference='Stop'
$project=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$kernel=(Resolve-Path (Join-Path $project '../vendor/SM-S926B-opensource/SM-S926B_16_Opensource/Kernel/kernel')).Path
$uapi=Join-Path $kernel 'include/uapi/drm'
$sgpu=Join-Path $kernel 'drivers/gpu/drm/samsung/gpu/sgpu'
if (Test-Path -LiteralPath $OutputDirectory) { throw 'Output already exists; choose a fresh directory.' }
$null=New-Item -ItemType Directory -Path $OutputDirectory
$output=(Resolve-Path $OutputDirectory).Path
$toolchain=Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64'
$clang=Join-Path $toolchain 'bin/clang.exe'
$sources=@((Join-Path $project 'tools/sgpu-shader-probe.c'),(Join-Path $project 'src/sgpu_layout.c'),(Join-Path $project 'src/sgpu_program.c'),(Join-Path $project 'src/sgpu_shader.c'),(Join-Path $project 'src/sgpu_submit_validate.c'),(Join-Path $project 'src/sgpu_submit.c'))
$flags=@('--target=aarch64-linux-android34',"--sysroot=$toolchain/sysroot",'-std=c11','-Wall','-Wextra','-Werror','-O2','-g','-fPIE',"-I$project/include","-I$uapi","-I$sgpu")
$binary=Join-Path $output 'sgpu-shader-probe'
& $clang @flags @sources -pie '-Wl,-z,max-page-size=16384' -o $binary
if ($LASTEXITCODE) { throw 'CS build failed' }
foreach ($source in $sources) {
    & $clang @flags --analyze '-Xanalyzer' '-analyzer-output=text' $source
    if ($LASTEXITCODE) { throw 'Static analysis failed' }
}
Copy-Item -LiteralPath (Join-Path $project 'tools/sgpu-shader-probe.c') -Destination $output
Copy-Item -LiteralPath (Join-Path $project 'tools/sgpu-shader-ib.h') -Destination $output
Copy-Item -LiteralPath (Join-Path $project 'src/sgpu_program.c') -Destination $output
Copy-Item -LiteralPath (Join-Path $project 'include/sgpu_program.h') -Destination $output
Copy-Item -LiteralPath (Join-Path $project 'src/sgpu_shader.c') -Destination $output
Copy-Item -LiteralPath (Join-Path $project 'include/sgpu_shader.h') -Destination $output
Copy-Item -LiteralPath (Join-Path $project 'include/sgpu_submit.h') -Destination $output
Copy-Item -LiteralPath (Join-Path $project 'src/sgpu_submit_ib.h') -Destination $output
Copy-Item -LiteralPath (Join-Path $project 'src/sgpu_submit_validate.h') -Destination $output
$inputs=@((Join-Path $project 'tools/sgpu-shader-ib.h'),(Join-Path $project 'src/sgpu_submit_ib.h'),(Join-Path $project 'src/sgpu_submit_validate.h'),(Join-Path $project 'include/sgpu_program.h'),(Join-Path $project 'include/sgpu_shader.h'),(Join-Path $project 'include/sgpu_submit.h'))+@($sources)+@((Join-Path $uapi 'sgpu_drm.h'),(Join-Path $uapi 'drm.h'),(Join-Path $sgpu 'soc15d.h'),(Join-Path $sgpu 'gfx_v10_0.c'))
@{compiler=(& $clang --version); flags=$flags; artifact=(Get-FileHash $binary);
    inputs=@($inputs|ForEach-Object {Get-FileHash -LiteralPath $_}); deviceTestsRun=$false
} | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $output 'build-manifest.json') -Encoding utf8
Get-FileHash $binary
