param(
    [string]$Adb='C:\Users\usuario\Downloads\platform-tools\adb.exe',
    [string]$Serial='RQCWC05E23D',
    [string]$Python='C:\Users\usuario\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe',
    [string]$Label=(Get-Date -Format 'yyyyMMdd-HHmmss')
)
$ErrorActionPreference='Stop'
if ($Label -notmatch '^[a-zA-Z0-9_-]{1,64}$') { throw 'Invalid output label' }
$repo=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$output=Join-Path $repo "quasar\build-gta-diag-capture-$Label"
if (Test-Path -LiteralPath $output) { throw 'Refusing to overwrite a capture' }
$appAndroidUser=& $Adb -s $Serial shell am get-current-user
if ($LASTEXITCODE) { throw 'ADB unavailable; no capture created' }
$appAndroidUser=($appAndroidUser -join '').Trim()
if ($appAndroidUser -notmatch '^\d+$') { throw 'Cannot identify current Android user' }
$package=& $Adb -s $Serial shell cmd package list packages --user $appAndroidUser -U app.gamenative
if ($LASTEXITCODE) { throw 'ADB unavailable; no capture created' }
$match=[regex]::Match(($package -join "`n"),'package:app\.gamenative\s+uid:(\d+)')
if (!$match.Success) { throw 'Cannot identify GameNative UID' }
$appUid=$match.Groups[1].Value
New-Item -ItemType Directory -Path $output | Out-Null
& $Adb -s $Serial logcat -d "--uid=$appUid" -b main -b system -b crash -v threadtime | Out-File -LiteralPath (Join-Path $output 'gamenative.log') -Encoding utf8
if ($LASTEXITCODE) { throw 'Logcat capture failed' }
$logs=@((Join-Path $output 'gamenative.log'))
& $Adb -s $Serial pull /sdcard/Android/data/app.gamenative/files/wine_logs/wine_debug.log (Join-Path $output 'wine_debug.log')
if (!$LASTEXITCODE) { $logs+=(Join-Path $output 'wine_debug.log') }
& $Python (Join-Path $PSScriptRoot 'summarize-gta-diag.py') @logs --output (Join-Path $output 'diagnostic-summary.json')
if ($LASTEXITCODE) { throw 'Diagnostic summary failed' }
Write-Output "capture=$output"
Write-Output 'Complete guest logs remain in ignored local outputs. No app restart, GPU probe or logcat clear was performed.'
