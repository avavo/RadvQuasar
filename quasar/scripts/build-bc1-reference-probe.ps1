param(
    [Parameter(Mandatory=$true)][string]$Output,
    [string]$Ndk = "$env:USERPROFILE/android-ndk-r29",
    [string]$Python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot/../..").Path
if (Test-Path -LiteralPath $Output) { throw 'Choose a fresh reference-probe directory' }
$baseline = Join-Path $Output 'original'
& "$PSScriptRoot/build-bcn-pattern-probe.ps1" -Output $baseline -Ndk $Ndk
if ($LASTEXITCODE) { throw 'Original probe build failed' }
$manifest = Get-Content -LiteralPath (Join-Path $baseline 'build-manifest.json') -Raw | ConvertFrom-Json
$source = Join-Path $repo 'quasar/tools/vk-bcn-pattern-probe.c'
$captureSource = Join-Path $Output 'bc1-reference-capture.c'
$text = [IO.File]::ReadAllText($source)
$needle = 'if (linear && !stock_oracle) {'
if ($text.Split($needle).Length -ne 2) { throw 'Reference-capture guard changed; review the transformation' }
$text = $text.Replace($needle, 'if (linear && !stock_oracle && !getenv("BCN_NATIVE_CAPTURE")) {')
$needle = 'stock_oracle ? "stock" : "cpu"'
if ($text.Split($needle).Length -ne 2) { throw 'Oracle label changed; review the transformation' }
$text = $text.Replace($needle, 'stock_oracle ? "stock" : getenv("BCN_NATIVE_CAPTURE") ? "capture" : "cpu"')
[IO.File]::WriteAllText($captureSource, $text, (New-Object Text.UTF8Encoding $false))
$compiler = Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
$flags = @($manifest.flags) + @("-I$repo/quasar/tools")
& $compiler @flags $captureSource '-ldl' '-lm' '-o' (Join-Path $Output 'vk-bcn-pattern-probe')
if ($LASTEXITCODE) { throw 'Reference capture compilation failed' }
foreach ($item in $manifest.outputs) {
    if ($item.name -ne 'vk-bcn-pattern-probe') {
        Copy-Item -LiteralPath (Join-Path $baseline $item.name) -Destination (Join-Path $Output $item.name)
    }
}
$manifest.flags = $flags
$manifest.inputs = @($manifest.inputs) + @($captureSource, $PSCommandPath | ForEach-Object {
    [ordered]@{path=$_; sha256=(Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash.ToLowerInvariant()}
})
foreach ($item in $manifest.outputs) {
    $item.sha256 = (Get-FileHash -LiteralPath (Join-Path $Output $item.name) -Algorithm SHA256).Hash.ToLowerInvariant()
}
$manifest | Add-Member -NotePropertyName source_transform -NotePropertyValue 'BCN_NATIVE_CAPTURE skips an unsupported CPU filtered reference and labels the stock capture. Quasar still compares against the stock readback at tolerance zero. The common probe source is unchanged.'
$manifest | ConvertTo-Json -Depth 7 | Set-Content -LiteralPath (Join-Path $Output 'build-manifest.json') -Encoding utf8
Write-Output 'bc1_reference_build=PASS'
