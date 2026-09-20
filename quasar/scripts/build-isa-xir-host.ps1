param([Parameter(Mandatory=$true)][string]$OutputDirectory,
    [string]$Zig = "C:\Users\usuario\tools\zigx\zig-x86_64-windows-0.15.2\zig.exe")
$ErrorActionPreference='Stop'
$project=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (Test-Path -LiteralPath $OutputDirectory) { throw 'Output already exists; choose a fresh directory.' }
$null=New-Item -ItemType Directory -Path $OutputDirectory
$output=(Resolve-Path $OutputDirectory).Path
$flags=@('cc','-std=c11','-Wall','-Wextra','-Werror','-O2','-g',"-I$project\include")
& $Zig @flags (Join-Path $project 'src\sgpu_program.c') (Join-Path $project 'src\sgpu_xirp.c') (Join-Path $project 'src\sgpu_config.c') (Join-Path $project 'tests\test_xir_prog.c') -o (Join-Path $output 'test_xir_prog.exe')
if ($LASTEXITCODE) { throw 'xir_prog build failed' }
& $Zig @flags (Join-Path $project 'src\sgpu_program.c') (Join-Path $project 'src\sgpu_isa.c') (Join-Path $project 'tests\test_isa.c') -o (Join-Path $output 'test_isa.exe')
if ($LASTEXITCODE) { throw 'isa build failed' }
& $Zig @flags (Join-Path $project 'src\sgpu_program.c') (Join-Path $project 'src\sgpu_xirp.c') (Join-Path $project 'src\sgpu_config.c') (Join-Path $project 'tests\test_xirp_multi.c') -o (Join-Path $output 'test_xirp_multi.exe')
if ($LASTEXITCODE) { throw 'xirp_multi build failed' }
& $Zig @flags (Join-Path $project 'src\sgpu_program.c') (Join-Path $project 'src\sgpu_xirp.c') (Join-Path $project 'src\sgpu_config.c') (Join-Path $project 'tests\test_config.c') -o (Join-Path $output 'test_config.exe')
if ($LASTEXITCODE) { throw 'config build failed' }
& $Zig @flags (Join-Path $project 'src\sgpu_program.c') (Join-Path $project 'src\sgpu_xirp.c') (Join-Path $project 'src\sgpu_config.c') (Join-Path $project 'tests\test_xirp_ra.c') -o (Join-Path $output 'test_xirp_ra.exe')
if ($LASTEXITCODE) { throw 'xirp_ra build failed' }
& $Zig @flags (Join-Path $project 'src\sgpu_program.c') (Join-Path $project 'src\sgpu_xirp.c') (Join-Path $project 'src\sgpu_config.c') (Join-Path $project 'tests\test_xirp_formats.c') -o (Join-Path $output 'test_xirp_formats.exe')
if ($LASTEXITCODE) { throw 'xirp_formats build failed' }
$xirExe = (Resolve-Path (Join-Path $output 'test_xir_prog.exe')).Path
$isaExe = (Resolve-Path (Join-Path $output 'test_isa.exe')).Path
# Native test binaries log progress to stderr; PowerShell 5.1 escalates that
# to error records. Route through cmd so the merged streams land in files and
# only the exit code decides pass/fail (same pattern as capture-adb.ps1).
$null = cmd /c "`"$xirExe`" >`"$output\xir_prog_stdout.txt`" 2>`"$output\xir_prog_stderr.txt`""
if ($LASTEXITCODE) { throw 'xir_prog test failed (see xir_prog_stderr.txt)' }
$null = cmd /c "`"$isaExe`" >`"$output\isa_stdout.txt`" 2>`"$output\isa_stderr.txt`""
if ($LASTEXITCODE) { throw 'isa test failed (see isa_stderr.txt)' }
$multiExe = (Resolve-Path (Join-Path $output 'test_xirp_multi.exe')).Path
$null = cmd /c "`"$multiExe`" >`"$output\xirp_multi_stdout.txt`" 2>`"$output\xirp_multi_stderr.txt`""
if ($LASTEXITCODE) { throw 'xirp_multi test failed (see xirp_multi_stderr.txt)' }
$configExe = (Resolve-Path (Join-Path $output 'test_config.exe')).Path
$null = cmd /c "`"$configExe`" >`"$output\config_stdout.txt`" 2>`"$output\config_stderr.txt`""
if ($LASTEXITCODE) { throw 'config test failed (see config_stderr.txt)' }
$raExe = (Resolve-Path (Join-Path $output 'test_xirp_ra.exe')).Path
$null = cmd /c "`"$raExe`" >`"$output\xirp_ra_stdout.txt`" 2>`"$output\xirp_ra_stderr.txt`""
if ($LASTEXITCODE) { throw 'xirp_ra test failed (see xirp_ra_stderr.txt)' }
$formatsExe = (Resolve-Path (Join-Path $output 'test_xirp_formats.exe')).Path
$null = cmd /c "`"$formatsExe`" >`"$output\xirp_formats_stdout.txt`" 2>`"$output\xirp_formats_stderr.txt`""
if ($LASTEXITCODE) { throw 'xirp_formats test failed (see xirp_formats_stderr.txt)' }
Get-Content (Join-Path $output 'xir_prog_stdout.txt')
Get-Content (Join-Path $output 'isa_stdout.txt')
Get-Content (Join-Path $output 'xirp_multi_stdout.txt')
Get-Content (Join-Path $output 'config_stdout.txt')
Get-Content (Join-Path $output 'xirp_ra_stdout.txt')
Get-Content (Join-Path $output 'xirp_formats_stdout.txt')
