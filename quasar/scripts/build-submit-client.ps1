param([Parameter(Mandatory=$true)][string]$OutputDirectory,
    [switch]$Pipeline,
    [switch]$SsboEncoding,
    [switch]$Session,
    [switch]$SessionRebind,
    [switch]$SessionFailure,
    [string]$Ndk = "$env:LOCALAPPDATA\Android\Sdk\ndk\27.0.12077973")
$ErrorActionPreference='Stop'
if (([int]$Pipeline.IsPresent+[int]$SsboEncoding.IsPresent+[int]$Session.IsPresent+[int]$SessionRebind.IsPresent+[int]$SessionFailure.IsPresent) -gt 1) { throw 'Select one client' }
$project=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$kernel=(Resolve-Path (Join-Path $project '../vendor/SM-S926B-opensource/SM-S926B_16_Opensource/Kernel/kernel')).Path
$uapi=Join-Path $kernel 'include/uapi/drm'
$sgpu=Join-Path $kernel 'drivers/gpu/drm/samsung/gpu/sgpu'
if (Test-Path -LiteralPath $OutputDirectory) { throw 'Output already exists; choose a fresh directory.' }
$null=New-Item -ItemType Directory -Path $OutputDirectory
$output=(Resolve-Path $OutputDirectory).Path
$toolchain=Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64'
$clang=Join-Path $toolchain 'bin/clang.exe'
$sources=@((Join-Path $project 'tools/sgpu-submit-client.c'),
    (Join-Path $project 'src/sgpu_layout.c'),
    (Join-Path $project 'src/sgpu_program.c'),
    (Join-Path $project 'src/sgpu_submit_validate.c'),
    (Join-Path $project 'src/sgpu_submit.c'))
$flags=@('--target=aarch64-linux-android34',"--sysroot=$toolchain/sysroot",'-std=c11','-Wall','-Wextra','-Werror','-O2','-g','-fPIE',"-I$project/include","-I$uapi","-I$sgpu")
$binary=Join-Path $output 'sgpu-submit-client'
if ($SsboEncoding) {
    $sources[0]=Join-Path $project 'tools/sgpu-ssbo-client.c'
    $binary=Join-Path $output 'sgpu-ssbo-client'
}
if ($Session) {
    $sources[0]=Join-Path $project 'tools/sgpu-session-client.c'
    $binary=Join-Path $output 'sgpu-session-client'
}
if ($SessionRebind) {
    $sources[0]=Join-Path $project 'tools/sgpu-session-rebind-client.c'
    $binary=Join-Path $output 'sgpu-session-rebind-client'
}
if ($SessionFailure) {
    $sources[0]=Join-Path $project 'tools/sgpu-session-failure-client.c'
    $binary=Join-Path $output 'sgpu-session-client'
}
if ($Pipeline) {
    $sources[0]=Join-Path $project 'tools/sgpu-pipeline-client.c'
    $sources+=@((Join-Path $project 'src/sgpu_pipeline.c'),(Join-Path $project 'src/sgpu_shader.c'),
        (Join-Path $project 'src/sgpu_pipeline_dispatch.c'),(Join-Path $project 'src/sgpu_pipeline_session.c'),(Join-Path $project 'src/sgpu_xir.c'))
    $binary=Join-Path $output 'sgpu-pipeline-client'
}
& $clang @flags @sources -pie '-Wl,-z,max-page-size=16384' -o $binary
if ($LASTEXITCODE) { throw 'submit client build failed' }
foreach ($source in $sources) {
    Copy-Item -LiteralPath $source -Destination $output
    & $clang @flags --analyze '-Xanalyzer' '-analyzer-output=text' $source
    if ($LASTEXITCODE) { throw 'Static analysis failed' }
}
Copy-Item -LiteralPath (Join-Path $project 'tools/sgpu-submit-client.c') -Destination $output
Copy-Item -LiteralPath (Join-Path $project 'src/sgpu_submit.c') -Destination $output
Copy-Item -LiteralPath (Join-Path $project 'src/sgpu_submit_ib.h') -Destination $output
Copy-Item -LiteralPath (Join-Path $project 'src/sgpu_submit_validate.h') -Destination $output
Copy-Item -LiteralPath (Join-Path $project 'src/sgpu_layout.c') -Destination $output
Copy-Item -LiteralPath (Join-Path $project 'src/sgpu_program.c') -Destination $output
Copy-Item -LiteralPath (Join-Path $project 'include/sgpu_submit.h') -Destination $output
Copy-Item -LiteralPath (Join-Path $project 'include/sgpu_program.h') -Destination $output
$inputs=@((Join-Path $project 'src/sgpu_submit_ib.h'),
    (Join-Path $project 'src/sgpu_submit_validate.h'),
    (Join-Path $project 'include/sgpu_submit.h'),
    (Join-Path $project 'include/sgpu_program.h'))+@($sources)+@(
    (Join-Path $uapi 'sgpu_drm.h'),(Join-Path $uapi 'drm.h'),
    (Join-Path $sgpu 'soc15d.h'),(Join-Path $sgpu 'gfx_v10_0.c'))
if ($Pipeline) {
    foreach ($header in @('include/sgpu_xir.h','src/sgpu_pipeline_internal.h')) {
        $inputs+=Join-Path $project $header
        Copy-Item -LiteralPath (Join-Path $project $header) -Destination $output
    }
    $inputs+=@((Join-Path $project 'include/sgpu_pipeline.h'),(Join-Path $project 'include/sgpu_shader.h'))
    foreach ($source in $sources) { Copy-Item -LiteralPath $source -Destination $output }
    Copy-Item -LiteralPath (Join-Path $project 'include/sgpu_pipeline.h') -Destination $output
    Copy-Item -LiteralPath (Join-Path $project 'include/sgpu_shader.h') -Destination $output
}
@{compiler=(& $clang --version); flags=$flags; artifact=(Get-FileHash $binary);
    inputs=@($inputs|ForEach-Object {Get-FileHash -LiteralPath $_}); deviceTestsRun=$false
} | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $output 'build-manifest.json') -Encoding utf8
Get-FileHash $binary
