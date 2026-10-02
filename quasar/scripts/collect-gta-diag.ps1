param(
    [string]$Adb='C:\Users\usuario\Downloads\platform-tools\adb.exe',
    [string]$Serial='RQCWC05E23D',
    [string]$Python='C:\Users\usuario\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe',
    [string]$Label=(Get-Date -Format 'yyyyMMdd-HHmmss'),
    [string]$Package='app.gamenative',
    [string]$WineLog=''
)
$ErrorActionPreference='Stop'
if ($Label -notmatch '^[a-zA-Z0-9_-]{1,64}$') { throw 'Invalid output label' }
if ($Package -notmatch '^[a-zA-Z][a-zA-Z0-9_]*(\.[a-zA-Z0-9_]+)+$') { throw 'Invalid Android package' }
if (!$WineLog -and $Package -eq 'app.gamenative') { $WineLog='/sdcard/Android/data/app.gamenative/files/wine_logs/wine_debug.log' }
$repo=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$output=Join-Path $repo "quasar\build-gta-diag-capture-$Label"
if (Test-Path -LiteralPath $output) { throw 'Refusing to overwrite a capture' }
$appAndroidUser=& $Adb -s $Serial shell am get-current-user
if ($LASTEXITCODE) { throw 'ADB unavailable; no capture created' }
$appAndroidUser=($appAndroidUser -join '').Trim()
if ($appAndroidUser -notmatch '^\d+$') { throw 'Cannot identify current Android user' }
$packageList=& $Adb -s $Serial shell cmd package list packages --user $appAndroidUser -U $Package
if ($LASTEXITCODE) { throw 'ADB unavailable; no capture created' }
$match=[regex]::Match(($packageList -join "`n"),('package:'+ [regex]::Escape($Package) +'\s+uid:(\d+)'))
if (!$match.Success) { throw "Cannot identify UID for $Package" }
$appUid=$match.Groups[1].Value
New-Item -ItemType Directory -Path $output | Out-Null
$logName=if($Package -eq 'app.gamenative'){'gamenative.log'}else{'guest.log'}
& $Adb -s $Serial logcat -d "--uid=$appUid" -b main -b system -b crash -v threadtime | Out-File -LiteralPath (Join-Path $output $logName) -Encoding utf8
if ($LASTEXITCODE) { throw 'Logcat capture failed' }
$logs=@((Join-Path $output $logName))
if ($WineLog) {
    & $Adb -s $Serial pull $WineLog (Join-Path $output 'wine_debug.log')
    if (!$LASTEXITCODE) { $logs+=(Join-Path $output 'wine_debug.log') }
}
& $Python (Join-Path $PSScriptRoot 'summarize-gta-diag.py') @logs --output (Join-Path $output 'diagnostic-summary.json')
if ($LASTEXITCODE) { throw 'Diagnostic summary failed' }
Write-Output "capture=$output"
Write-Output 'Complete guest logs remain in ignored local outputs. No app restart, GPU probe or logcat clear was performed.'
