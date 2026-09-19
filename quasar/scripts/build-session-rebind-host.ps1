param(
    [string]$Zig = 'zig',
    [string]$OutputDirectory
)
$ErrorActionPreference='Stop'
$project=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (!$OutputDirectory) { $OutputDirectory=Join-Path $project 'build-session-rebind-host' }
if (Test-Path -LiteralPath $OutputDirectory) { throw 'Choose a fresh output directory' }
$null=New-Item -ItemType Directory -Path $OutputDirectory
$output=(Resolve-Path $OutputDirectory).Path
$binary=Join-Path $output 'test_pipeline_session_rebind.exe'
$sources=@('src/sgpu_pipeline.c','src/sgpu_pipeline_session.c','src/sgpu_submit_validate.c','src/sgpu_xir.c',
    'src/sgpu_shader.c','src/sgpu_program.c','tests/test_pipeline_session_rebind.c') |
    ForEach-Object {Join-Path $project $_}
$arguments=@('cc','-target','x86_64-windows-gnu','-std=c11','-Wall','-Wextra',
    '-Werror','-O2','-g',"-I$project/include","-I$project/src")+$sources+@('-o',$binary)
& $Zig @arguments
if ($LASTEXITCODE) { throw 'Host build failed' }
& $binary
if ($LASTEXITCODE) { throw 'Host test failed' }
@{compiler=(& $Zig cc --version);artifact=(Get-FileHash $binary);gpuTestsRun=$false;
  sources=@($sources|ForEach-Object {Get-FileHash $_})} |
  ConvertTo-Json -Depth 5 | Set-Content (Join-Path $output 'build-manifest.json') -Encoding utf8
Get-FileHash $binary
