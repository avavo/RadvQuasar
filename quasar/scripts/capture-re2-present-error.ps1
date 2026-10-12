param(
    [string]$Adb = 'C:\Users\usuario\Downloads\platform-tools\adb.exe',
    [string]$Serial,
    [string]$Package = 'com.winlator.vanilla',
    [string]$Output
)
$ErrorActionPreference = 'Stop'
if ($Package -notmatch '^[A-Za-z0-9_.]+$') { throw 'Invalid Android package name' }
if (-not (Test-Path -LiteralPath $Adb -PathType Leaf)) { throw 'ADB executable not found; pass -Adb with its path' }
if (-not $Serial) {
    $available = @(& $Adb devices | Where-Object { $_ -match '^([^\s]+)\s+device$' } | ForEach-Object { ($_ -split '\s+')[0] })
    if ($LASTEXITCODE -or $available.Count -ne 1) { throw 'Connect one authorized device or pass -Serial explicitly' }
    $Serial = $available[0]
}
if ($Serial -notmatch '^[A-Za-z0-9_.:-]+$') { throw 'Invalid ADB serial' }
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
if (-not $Output) { $Output = Join-Path ([Environment]::GetFolderPath('UserProfile')) "Downloads\quasar-re2-present-$stamp" }
if (Test-Path -LiteralPath $Output) { throw 'Refusing to overwrite an earlier capture' }
New-Item -ItemType Directory -Path $Output | Out-Null
foreach ($name in @('collector.txt', 'device.txt', 'winlator-version.txt', 'thermal.txt', 'android-crash.txt', 'android-relevant.txt')) {
    New-Item -ItemType File -Path (Join-Path $Output $name) | Out-Null
}
$adbPrefix = @('-s', $Serial)
$remoteScript = '/data/local/tmp/quasar-capture-re2-present.sh'
$remoteOutput = "/sdcard/Download/quasar-re2-present-$stamp"
& $Adb @adbPrefix push (Join-Path $PSScriptRoot 'capture-re2-present-error.sh') $remoteScript | Out-Null
if ($LASTEXITCODE) { throw 'Could not copy collector' }
& $Adb @adbPrefix shell "run-as $Package sh $remoteScript $remoteOutput" | Set-Content -LiteralPath (Join-Path $Output 'collector.txt') -Encoding utf8
$appReadSuccess = $LASTEXITCODE -eq 0
if ($appReadSuccess) {
    & $Adb @adbPrefix pull "$remoteOutput/" (Join-Path $Output 'app') | Out-Null
    if ($LASTEXITCODE) { throw 'Could not retrieve application capture' }
}
& $Adb @adbPrefix shell 'getprop ro.product.model; getprop ro.build.fingerprint; cat /proc/meminfo' | Set-Content -LiteralPath (Join-Path $Output 'device.txt') -Encoding utf8
& $Adb @adbPrefix shell "dumpsys package $Package" | Select-String 'versionName=|versionCode=|userId=' | Set-Content -LiteralPath (Join-Path $Output 'winlator-version.txt') -Encoding utf8
& $Adb @adbPrefix shell 'dumpsys thermalservice' | Set-Content -LiteralPath (Join-Path $Output 'thermal.txt') -Encoding utf8
& $Adb @adbPrefix logcat -d -v threadtime -b crash | Set-Content -LiteralPath (Join-Path $Output 'android-crash.txt') -Encoding utf8
& $Adb @adbPrefix logcat -d -v threadtime -b main -b system -b events -t 6000 |
    Where-Object { $_ -match 'winlator|RE2|re2\.exe|winevulkan|vkQueuePresent|RADV|SGPU|sgpu|lmkd|lowmemory|am_kill|am_proc_died|tombstone|Fatal signal|FEX|vkd3d|wrapper|WRAPPER' } |
    Set-Content -LiteralPath (Join-Path $Output 'android-relevant.txt') -Encoding utf8
& $Adb @adbPrefix shell "screencap -p $remoteOutput-screen.png"
& $Adb @adbPrefix pull "$remoteOutput-screen.png" (Join-Path $Output 'screen.png') | Out-Null
[ordered]@{
    collectedAt = (Get-Date).ToString('o')
    package = $Package
    applicationReadSucceeded = $appReadSuccess
    gameClosedByCollector = $false
    cacheCleared = $false
    persistentSettingsChanged = $false
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $Output 'capture.json') -Encoding utf8
Write-Output "Saved read-only capture: $Output"
if (-not $appReadSuccess) { Write-Warning 'run-as is unavailable for this Winlator build; Android crash/thermal/device logs were still captured' }
