param(
 [Parameter(Mandatory=$true)][string]$Binary,
 [Parameter(Mandatory=$true)][string]$Spirv,
 [Parameter(Mandatory=$true)][string]$ReportDirectory,
 [Parameter(Mandatory=$true)][ValidatePattern('^/data/local/tmp/[a-zA-Z0-9_-]+$')][string]$RemoteDirectory,
 [ValidatePattern('^0x[0-9a-fA-F]{1,8}$')][string]$FirstSeed='0x13579bdf',
 [ValidatePattern('^0x[0-9a-fA-F]{1,8}$')][string]$SecondSeed='0x2468ace0',
 [string]$Serial='RQCWC05E23D',
 [string]$Adb="$env:LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"
)
$ErrorActionPreference='Stop'
if(Test-Path -LiteralPath $ReportDirectory){throw 'Choose a fresh report'}
$null=New-Item -ItemType Directory -Path $ReportDirectory
$report=(Resolve-Path $ReportDirectory).Path
$binaryPath=(Resolve-Path $Binary).Path
$spirvPath=(Resolve-Path $Spirv).Path
@{binary=(Get-FileHash $binaryPath);spirv=(Get-FileHash $spirvPath);
 firstSeed=$FirstSeed;secondSeed=$SecondSeed;serial=$Serial;remote=$RemoteDirectory;
 timeoutSeconds=40;createdUtc=[DateTime]::UtcNow.ToString('o');runner=(Get-FileHash $PSCommandPath)} |
 ConvertTo-Json -Depth 5 | Set-Content "$report/inputs.json"
function Capture([string]$Label,[string]$Command) {
 & "$PSScriptRoot/capture-adb.ps1" -Serial $Serial -Label $Label -RemoteCommand $Command -ReportDirectory $report -Adb $Adb | Select-Object -Last 2
}
Capture identity 'getprop ro.product.model; getprop ro.build.PDA; date -u; cat /proc/uptime'
Capture create "test ! -e $RemoteDirectory && mkdir $RemoteDirectory"
if((Get-Content "$report/create.json" -Raw|ConvertFrom-Json).exitCode){throw 'Remote unavailable'}
& $Adb -s $Serial push $binaryPath "$RemoteDirectory/sgpu-nir-resource-rebind-client" 2>&1 | Tee-Object "$report/push-binary.log"
if($LASTEXITCODE){throw 'Binary push failed'}
& $Adb -s $Serial push $spirvPath "$RemoteDirectory/add1.spv" 2>&1 | Tee-Object "$report/push-spirv.log"
if($LASTEXITCODE){throw 'SPIR-V push failed'}
Capture chmod "chmod 755 $RemoteDirectory/sgpu-nir-resource-rebind-client"
if((Get-Content "$report/chmod.json" -Raw|ConvertFrom-Json).exitCode){throw 'chmod failed'}
Capture logcat-before 'logcat -b all -d -v epoch -t 2000'
Capture dmesg-before 'dmesg'
Capture run "timeout 40 $RemoteDirectory/sgpu-nir-resource-rebind-client $RemoteDirectory/add1.spv $FirstSeed $SecondSeed"
Capture logcat-after 'logcat -b all -d -v epoch -t 2000'
Capture dmesg-after 'dmesg'
if((Get-Content "$report/run.json" -Raw|ConvertFrom-Json).exitCode){throw 'NIR resource rebind failed; no retry'}
if(!(Select-String -LiteralPath "$report/run.log" -SimpleMatch 'nir_resource_rebind_gpu=PASS')){throw 'Missing pass marker'}
if((Get-Content "$report/logcat-after.json" -Raw|ConvertFrom-Json).exitCode){throw 'Diagnostic collection failed'}
'NIR resource rebind passed; inspect descriptor patch, BO-list replacement, fences and diagnostics.'
