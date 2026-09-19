param(
    [Parameter(Mandatory=$true)][string]$Serial,
    [Parameter(Mandatory=$true)][string]$Binary,
    [Parameter(Mandatory=$true)][string]$Spirv,
    [string]$ReferenceSpirv,
    [Parameter(Mandatory=$true)][string]$ReportDirectory,
    [Parameter(Mandatory=$true)][ValidatePattern('^/data/local/tmp/[a-zA-Z0-9_-]+$')][string]$RemoteDirectory,
    [string]$Adb="$env:LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"
)
$ErrorActionPreference='Stop'
if (Test-Path -LiteralPath $ReportDirectory) { throw 'Choose a fresh report directory' }
$null=New-Item -ItemType Directory -Path $ReportDirectory
$report=(Resolve-Path $ReportDirectory).Path
$binaryPath=(Resolve-Path $Binary).Path
$spirvPath=(Resolve-Path $Spirv).Path
$referenceHash=$null
if ($ReferenceSpirv) { $referencePath=(Resolve-Path $ReferenceSpirv).Path; $referenceHash=Get-FileHash $referencePath }
@{serial=$Serial; binary=(Get-FileHash $binaryPath); spirv=(Get-FileHash $spirvPath);
  remoteDirectory=$RemoteDirectory; referenceSpirv=$referenceHash; timeoutSeconds=40; runner=(Get-FileHash $PSCommandPath);
  createdUtc=[DateTime]::UtcNow.ToString('o')
} | ConvertTo-Json -Depth 5 | Set-Content "$report/inputs.json" -Encoding utf8
function Capture([string]$Label,[string]$Command) {
    & "$PSScriptRoot/capture-adb.ps1" -Serial $Serial -Label $Label -RemoteCommand $Command -ReportDirectory $report -Adb $Adb |
        Select-Object -Last 4
    return
}
Capture identity 'getprop ro.product.model; getprop ro.build.PDA; getprop ro.hardware; date -u; cat /proc/uptime'
Capture create "test ! -e $RemoteDirectory && mkdir $RemoteDirectory"
if ((Get-Content "$report/create.json" -Raw | ConvertFrom-Json).exitCode) { throw 'Remote directory unavailable' }
# Native adb writes progress to stderr; PowerShell 5.1 escalates that to a
# terminating error even when merged. Route pushes through cmd, which handles
# native stderr without inventing error records; exit code stays authoritative.
$adbExe = (Resolve-Path $Adb).Path
$null = cmd /c "`"$adbExe`" -s $Serial push `"$binaryPath`" $RemoteDirectory/sgpu-nir-client >`"$report/push-binary.log`" 2>&1"
if ($LASTEXITCODE) { throw 'Binary push failed' }
$null = cmd /c "`"$adbExe`" -s $Serial push `"$spirvPath`" $RemoteDirectory/shader.spv >`"$report/push-spirv.log`" 2>&1"
if ($LASTEXITCODE) { throw 'SPIR-V push failed' }
$clientArgs='--submit'
if ($ReferenceSpirv) {
    $null = cmd /c "`"$adbExe`" -s $Serial push `"$referencePath`" $RemoteDirectory/reference.spv >`"$report/push-reference.log`" 2>&1"
    if ($LASTEXITCODE) { throw 'Reference SPIR-V push failed' }
    $clientArgs="--submit-reference $RemoteDirectory/reference.spv"
}
Capture chmod "chmod 755 $RemoteDirectory/sgpu-nir-client"
if ((Get-Content "$report/chmod.json" -Raw | ConvertFrom-Json).exitCode) { throw 'Remote chmod failed' }
Capture logcat-before 'logcat -b all -d -v epoch -t 2000'
Capture dmesg-before 'dmesg'
# No Samsung compiler/capture/driver files are inputs to this executable.
Capture run "timeout 40 $RemoteDirectory/sgpu-nir-client $RemoteDirectory/shader.spv $clientArgs"
Capture logcat-after 'logcat -b all -d -v epoch -t 2000'
Capture dmesg-after 'dmesg'
Capture uptime-after 'date -u; cat /proc/uptime'
if ((Get-Content "$report/run.json" -Raw | ConvertFrom-Json).exitCode) {
    throw 'Client failed or timed out; no automatic retry. Inspect this report.'
}
if (!(Select-String -LiteralPath "$report/run.log" -SimpleMatch 'nir_gpu_comparison=PASS')) {
    throw 'No positive completion marker; inspect evidence'
}
foreach ($label in @('logcat-after','uptime-after')) {
    if ((Get-Content "$report/$label.json" -Raw | ConvertFrom-Json).exitCode) {
        throw "Client passed, but $label collection failed; preserve evidence and collect recovery logs without resubmitting."
    }
}
Write-Output 'Client checks passed. Audit logcat/dmesg availability and fault/reset evidence before declaring milestone complete.'
