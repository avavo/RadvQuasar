param(
    [Parameter(Mandatory=$true)][string]$Serial,
    [Parameter(Mandatory=$true)][string]$Label,
    [Parameter(Mandatory=$true)][string]$RemoteCommand,
    [Parameter(Mandatory=$true)][string]$ReportDirectory,
    [string]$Adb = "$env:LOCALAPPDATA\Android\Sdk\platform-tools\adb.exe"
)
$ErrorActionPreference = 'Stop'
if ($Label -notmatch '^[a-zA-Z0-9_-]+$') { throw 'Invalid capture label' }
$null = New-Item -ItemType Directory -Force -Path $ReportDirectory
$log = Join-Path $ReportDirectory "$Label.log"
if (Test-Path -LiteralPath $log) { throw "Capture exists: $log" }
$started = [DateTime]::UtcNow.ToString('o')
# adb merges device-side stderr (e.g. dmesg permission denials without root)
# into the merged stream; under PowerShell 5.1 those lines become ErrorRecords
# that a Stop-preference caller escalates. Route through cmd so the merged
# output is plain strings and the exit code stays the only failure signal.
$adbExe = (Resolve-Path $Adb).Path
$output = cmd /c "`"$adbExe`" -s $Serial shell `"$RemoteCommand`" 2>&1"
$code = $LASTEXITCODE
[System.IO.File]::WriteAllLines([System.IO.Path]::GetFullPath($log), [string[]]@($output), [System.Text.UTF8Encoding]::new($false))
@{serial=$Serial; command=$RemoteCommand; exitCode=$code; startedUtc=$started;
  finishedUtc=[DateTime]::UtcNow.ToString('o'); logSha256=(Get-FileHash -LiteralPath $log).Hash
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $ReportDirectory "$Label.json") -Encoding utf8
$output
Write-Output "ADB exit=$code capture=$log"
