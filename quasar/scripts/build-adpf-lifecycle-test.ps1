param(
    [Parameter(Mandatory)][string]$MesaSource,
    [Parameter(Mandatory)][string]$Output,
    [string]$Ndk='C:/Users/usuario/android-ndk-r29'
)
$ErrorActionPreference='Stop'
if (Test-Path -LiteralPath $Output) { throw 'Refusing to overwrite an output' }
New-Item -ItemType Directory -Path $Output | Out-Null
$repo=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$cc=Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
& $cc '-std=gnu11' '-O2' '-g' '-Wall' '-Wextra' '-Werror' `
    '-I' (Join-Path $MesaSource 'include') '-I' (Join-Path $MesaSource 'src') `
    '-I' (Join-Path $MesaSource 'src/vulkan/runtime') `
    (Join-Path $repo 'quasar/tests/adpf_lifecycle_device.c') '-llog' '-ldl' `
    '-o' (Join-Path $Output 'adpf-lifecycle-device')
if ($LASTEXITCODE) { throw 'Lifecycle test compilation failed' }
Write-Output 'adpf_test=BUILT gpu_tested=0 uses_mock_hint_service=1'
