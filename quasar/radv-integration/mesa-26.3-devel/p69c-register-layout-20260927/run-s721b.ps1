param(
    [string]$Adb = 'C:\Users\marik\qbuild\platform-tools\adb.exe',
    [string]$IcdRef = 'C:\Users\marik\qbuild\out\icd_ref.so',
    [string]$IcdNew = 'C:\Users\marik\qbuild\out\icd_p69c.so',
    [string]$Harness = 'C:\Users\marik\qbuild\out\vktri',
    [string]$Shaders = "$PSScriptRoot\..\..\..\..\data\devices\SM-S926B\2026-09-22-p62-graphics-capture-01\raw",
    [int]$N = 10,
    [switch]$SmokeOnly,
    [string]$OutDir = "$PSScriptRoot\..\..\..\..\data\devices\SM-S721B\2026-09-27-p69c-01"
)
# P6.9c on the SM-S721B (Galaxy S24 FE, Exynos 2400). No root: adb shell (uid 2000).
# 1. checks the phone, 2. pushes and hash-checks every file, 3. smoke run (1 iteration,
# stock + off), 4. full A/B (skipped with -SmokeOnly), 5. pulls raw results into $OutDir.
# 'Continue', not 'Stop': in Windows PowerShell 5.1 any adb stderr line merged with 2>&1 would
# otherwise abort the run. Every check below throws explicitly instead.
$ErrorActionPreference = 'Continue'
$remote = '/data/local/tmp/quasar-p69c'
if (-not (Test-Path -LiteralPath $Adb)) { throw "adb not found: $Adb" }

function Shell([string]$cmd) {
    $out = & $Adb shell $cmd 2>&1
    return ($out | ForEach-Object { "$_".TrimEnd("`r") })
}

# 1. Device
$devices = @(& $Adb devices | Select-Object -Skip 1 | Where-Object { $_ -match '\S' })
if ($devices.Count -ne 1) { throw "Expected exactly one adb device, got: $($devices -join '; ')" }
if ($devices[0] -match 'unauthorized') { throw 'Phone shows "unauthorized": unlock it and accept the USB debugging prompt' }
if ($devices[0] -notmatch '\sdevice$') { throw "Device not ready: $($devices[0])" }
$model = (Shell 'getprop ro.product.model') -join ''
$hw = (Shell 'getprop ro.hardware') -join ''
if ($model -notmatch '^SM-S721' -or $hw -ne 's5e9945') {
    throw "Not an Exynos 2400 S24 FE (model=$model hardware=$hw)"
}
$render = (Shell 'ls -l /dev/dri/renderD128; test -r /dev/dri/renderD128 -a -w /dev/dri/renderD128 && echo RENDER_RW=1 || echo RENDER_RW=0') -join "`n"
if ($render -notmatch 'RENDER_RW=1') { throw "adb shell cannot open /dev/dri/renderD128:`n$render" }
$identity = [ordered]@{
    model = $model; hardware = $hw
    serial = (Shell 'getprop ro.serialno') -join ''
    fingerprint = (Shell 'getprop ro.build.fingerprint') -join ''
    selinux = (Shell 'getenforce') -join ''
    id = (Shell 'id') -join ''
    render = $render
}
$identity | Format-List | Out-String | Write-Host

# 2. Push
$files = [ordered]@{
    'gfx/vktri'             = $Harness
    'gfx/triangle.vert.spv' = Join-Path $Shaders 'triangle.vert.spv'
    'gfx/triangle.frag.spv' = Join-Path $Shaders 'triangle.frag.spv'
    'icd_ref.so'            = $IcdRef
    'icd_p69c.so'           = $IcdNew
    'run-p69c-ab.sh'        = Join-Path $PSScriptRoot 'run-p69c-ab.sh'
}
Shell "mkdir -p $remote/gfx" | Out-Null
$hashes = [ordered]@{}
foreach ($k in $files.Keys) {
    $local = (Resolve-Path -LiteralPath $files[$k] -ErrorAction Stop).Path
    & $Adb push $local "$remote/$k" | Out-Null
    if ($LASTEXITCODE) { throw "adb push failed: $k" }
    $lh = (Get-FileHash $local -Algorithm SHA256).Hash.ToLower()
    $rh = ((Shell "sha256sum $remote/$k") -join '').Split(' ')[0]
    if ($lh -ne $rh) { throw "hash mismatch after push: $k local=$lh remote=$rh" }
    $hashes[$k] = $lh
    "pushed {0,-24} {1}" -f $k, $lh
}
Shell "chmod 755 $remote/gfx/vktri $remote/run-p69c-ab.sh" | Out-Null

function Run-AB([string]$configs, [int]$n, [string]$tag) {
    Write-Host "== $tag : CONFIGS=$configs N=$n"
    $log = & $Adb shell "cd $remote && HARNESS=./gfx/vktri CONFIGS='$configs' sh run-p69c-ab.sh ./icd_ref.so ./icd_p69c.so $n" 2>&1 |
        ForEach-Object { "$_".TrimEnd("`r") }
    $log | Select-Object -Last 20 | Write-Host
    $dir = ($log | Select-String -Pattern '^results in (\S+)' | Select-Object -Last 1).Matches.Groups[1].Value
    if (-not $dir) { throw "$tag produced no results directory" }
    return @{ Dir = $dir; Log = $log }
}

# 3. Smoke: the stock driver must pass and the new ICD must load, draw and report its knobs.
$smoke = Run-AB 'stock off' 1 'smoke'
$results = @($smoke)
if (-not $SmokeOnly) {
    # 4. Full A/B
    $results += Run-AB 'stock ref off cvc rsrc4 rmi all' $N 'full'
}

# 5. Pull
New-Item -ItemType Directory -Force "$OutDir\raw" | Out-Null
foreach ($r in $results) { & $Adb pull $r.Dir "$OutDir\raw\" | Out-Null }
[ordered]@{
    date = (Get-Date).ToString('s'); device = $identity; pushed_sha256 = $hashes
    remote_results = @($results | ForEach-Object { $_.Dir }); n = $N; smoke_only = [bool]$SmokeOnly
} | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath "$OutDir\manifest.json" -Encoding ascii
"results pulled to $OutDir\raw"
