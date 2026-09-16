param(
 [Parameter(Mandatory=$true)][string]$Binary,
 [Parameter(Mandatory=$true)][string]$ReportDirectory,
 [Parameter(Mandatory=$true)][ValidatePattern('^/data/local/tmp/[a-zA-Z0-9_-]+$')][string]$RemoteDirectory,
 [ValidatePattern('^0x[0-9a-fA-F]{1,8}$')][string]$Seed='0x13579bdf',
 [switch]$Inplace,
 [string]$Spirv,
 [string]$Serial='RQCWC05E23D',
 [string]$Adb="$env:LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"
)
$ErrorActionPreference='Stop'
if($Spirv -and $Inplace){throw 'Select SPIR-V or native in-place input'}
if(Test-Path -LiteralPath $ReportDirectory){throw 'Choose a fresh report'}
$null=New-Item -ItemType Directory -Path $ReportDirectory
$report=(Resolve-Path $ReportDirectory).Path
$binaryPath=(Resolve-Path $Binary).Path
$spirvHash=$null
if($Spirv){$spirvPath=(Resolve-Path $Spirv).Path; $spirvHash=Get-FileHash $spirvPath}
@{binary=(Get-FileHash $binaryPath);seed=$Seed;inplace=$Inplace.IsPresent;serial=$Serial;
 spirv=$spirvHash;remote=$RemoteDirectory;timeoutSeconds=40;createdUtc=[DateTime]::UtcNow.ToString('o');runner=(Get-FileHash $PSCommandPath)} |
 ConvertTo-Json -Depth 5 | Set-Content "$report/inputs.json"
function Capture([string]$Label,[string]$Command) {
 & "$PSScriptRoot/capture-adb.ps1" -Serial $Serial -Label $Label -RemoteCommand $Command -ReportDirectory $report -Adb $Adb | Select-Object -Last 2
}
Capture identity 'getprop ro.product.model; getprop ro.build.PDA; date -u; cat /proc/uptime'
Capture create "test ! -e $RemoteDirectory && mkdir $RemoteDirectory"
if((Get-Content "$report/create.json" -Raw|ConvertFrom-Json).exitCode){throw 'Remote unavailable'}
& $Adb -s $Serial push $binaryPath "$RemoteDirectory/sgpu-session-client" 2>&1 | Tee-Object "$report/push.log"
if($LASTEXITCODE){throw 'Push failed'}
if($Spirv){
 & $Adb -s $Serial push $spirvPath "$RemoteDirectory/shader.spv" 2>&1 | Tee-Object "$report/push-spirv.log"
 if($LASTEXITCODE){throw 'SPIR-V push failed'}
}
Capture chmod "chmod 755 $RemoteDirectory/sgpu-session-client"
if((Get-Content "$report/chmod.json" -Raw|ConvertFrom-Json).exitCode){throw 'chmod failed'}
Capture logcat-before 'logcat -b all -d -v epoch -t 2000'
Capture dmesg-before 'dmesg'
$clientArgs=if($Inplace){"--inplace $Seed"}else{$Seed}
if($Spirv){$clientArgs="$RemoteDirectory/shader.spv $Seed"}
Capture run "timeout 40 $RemoteDirectory/sgpu-session-client $clientArgs"
Capture logcat-after 'logcat -b all -d -v epoch -t 2000'
Capture dmesg-after 'dmesg'
if((Get-Content "$report/run.json" -Raw|ConvertFrom-Json).exitCode){throw 'Session failed; no retry'}
if(!(Select-String -LiteralPath "$report/run.log" -SimpleMatch 'persistent_gpu=PASS')){throw 'Missing pass marker'}
if((Get-Content "$report/logcat-after.json" -Raw|ConvertFrom-Json).exitCode){throw 'Diagnostic collection failed'}
'Session passed; inspect context and diagnostic logs.'
