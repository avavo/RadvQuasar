param([string]$Run, [string]$Scene, [string]$Icd, [string[]]$Cfg)
# probe-cfg.ps1 -Run a -Scene blend6_7 -Icd ./icd_p70d.so -Cfg 'stock=X=1','def=X=1'
$ErrorActionPreference = 'Continue'
$adb = 'C:\Users\marik\qbuild\platform-tools\adb.exe'; $r = '/data/local/tmp/quasar-p69c'
& $adb shell "sh $r/probe-cfg.sh $Icd $Run $Scene $($Cfg -join ' ')"
$w = "C:\Users\marik\qbuild\scenes\cfg-$Run"
New-Item -ItemType Directory -Force $w | Out-Null
& $adb pull "$r/l1/cfg-$Run" $w | Out-Null
$py = "$env:USERPROFILE\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
& $py $PSScriptRoot\cfgcmp.py "$w\cfg-$Run" $Scene
