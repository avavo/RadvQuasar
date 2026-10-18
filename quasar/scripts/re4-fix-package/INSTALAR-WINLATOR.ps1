param(
    [string]$AdbPath = "C:/Users/usuario/Downloads/platform-tools/adb.exe",
    [string]$Serial = "",
    [string]$GameDir = "/storage/emulated/0/Games emuladores/pc/games pc/Resident-Evil-4-Remake-AnkerGames/RESIDENT EVIL 4",
    [switch]$SemEspelho
)
# Instala o Wrapper corrigido, aplica a correcao de arquivos soltos do RE Engine
# (natives/STM/.ciopfs) na pasta do jogo e, salvo -SemEspelho, cria o espelho local
# C:\QuasarGames\RE4 e aponta o atalho para ele. Feche o conteiner antes de rodar.
$ErrorActionPreference = 'Stop'
if (!(Test-Path -LiteralPath $AdbPath)) { $AdbPath = (Get-Command adb.exe -ErrorAction Stop).Source }
$SerialArgs = @()
if ($Serial) { $SerialArgs = @('-s', $Serial) }
function Invoke-QuasarAdb {
    & $AdbPath @SerialArgs @args
    if ($LASTEXITCODE -ne 0) { throw 'Falha no ADB; veja a mensagem acima.' }
}
if ($GameDir.Contains("'") -or $GameDir.Contains('"')) { throw 'Caminho do jogo com aspas nao suportado.' }

Invoke-QuasarAdb get-state
$Stage = 'cache/quasar-re4-fix-20261018'
Invoke-QuasarAdb shell "run-as com.winlator.vanilla mkdir -p $Stage/winlator"
foreach ($Name in @('instalar.sh', 'espelho-re4.sh', 'winlator/libvulkan_wrapper.so', 'winlator/SHA256SUMS')) {
    $Tmp = '/data/local/tmp/quasar-re4-fix-' + ($Name -replace '/', '-')
    Invoke-QuasarAdb push (Join-Path $PSScriptRoot $Name) $Tmp
    Invoke-QuasarAdb shell "run-as com.winlator.vanilla cp $Tmp $Stage/$Name"
}

Write-Host '1/3 Wrapper corrigido (subgrupos + ADPF)'
Invoke-QuasarAdb shell "run-as com.winlator.vanilla sh $Stage/instalar.sh"

Write-Host '2/3 Correcao de arquivos soltos do RE Engine (natives/STM/.ciopfs)'
Invoke-QuasarAdb shell "[ -d '$GameDir' ] && mkdir -p '$GameDir/natives/STM' && touch '$GameDir/natives/STM/.ciopfs' && ls -la '$GameDir/natives/STM'"

if ($SemEspelho) {
    Write-Host '3/3 Espelho local ignorado (-SemEspelho)'
} else {
    Write-Host '3/3 Espelho local C:\QuasarGames\RE4 e atalho'
    Invoke-QuasarAdb shell "run-as com.winlator.vanilla sh $Stage/espelho-re4.sh '$GameDir' re4.exe RE4"
}
Write-Host 'Pronto. Abra o Winlator e inicie o RE4 pelo atalho de sempre.'
