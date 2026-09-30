param(
    [string]$Root = 'C:\Users\marik\qbuild',
    [string]$Quasar = "$PSScriptRoot\..\..\.."
)
# Builds the P5/P6 compute regression set for test-p6-device.sh / test-abi-device.sh:
#   vkl (tools/vk-compute-live.c), vkm (tools/vk-compute-matrix.c) and every SPIR-V both
#   scripts reference, laid out exactly as they expect. Three families are not in the repo
#   as files and are generated here from the checked-in sources:
#     spv/add1_N.spv  vk_add1.comp with local_size_x = N
#     konst/kK.spv    C[i] = A[i] + K over the same A/B/C layout as tests/alu/*.comp
#     spv/liveN_64    vk_liveN.comp (already local_size_x = 64)
$ErrorActionPreference = 'Continue'
$q = (Resolve-Path $Quasar).Path
$out = "$Root\compute"
$bin = "$Root\android-ndk-r29\toolchains\llvm\prebuilt\windows-x86_64\bin"
$glslang = "$Root\glslang\bin\glslangValidator.exe"
$gen = "$out\generated"
foreach ($d in $out, "$out\spv", "$out\alu", "$out\cfg", "$out\konst", $gen) { New-Item -ItemType Directory -Force $d | Out-Null }
$failed = 0

function Spv([string]$src, [string]$dst) {
    $r = & $glslang -V --target-env vulkan1.1 $src -o $dst 2>&1
    if ($LASTEXITCODE) { Write-Host "SPIRV FAIL $src`n$($r -join "`n")"; $script:failed++ } else { Write-Host "spv  $dst" }
}

foreach ($t in @(@('vk-compute-live.c', 'vkl'), @('vk-compute-matrix.c', 'vkm'))) {
    $r = & "$bin\aarch64-linux-android34-clang.cmd" -O2 -Wall -o "$out\$($t[1])" "$q\tools\$($t[0])" -ldl 2>&1
    if ($LASTEXITCODE) { Write-Host "CC FAIL $($t[0])`n$($r -join "`n")"; $failed++ } else { Write-Host "bin  $($t[1])" }
}

$add1 = Get-Content "$q\tests\vk_add1.comp" -Raw
foreach ($n in 1, 32, 64, 128, 256, 512, 1024) {
    $src = "$gen\add1_$n.comp"
    [IO.File]::WriteAllText($src, ($add1 -replace 'local_size_x = 64', "local_size_x = $n"))
    Spv $src "$out\spv\add1_$n.spv"
}
Spv "$q\tests\vk_add1_8x8.comp" "$out\spv\add1_8x8.spv"
foreach ($n in 3, 4, 8) { Spv "$q\tests\vk_live$n.comp" "$out\spv\live${n}_64.spv" }
foreach ($op in 'sub', 'and', 'or', 'xor', 'min', 'max', 'shl', 'lshr', 'ashr', 'not', 'cmplt', 'sel') {
    Spv "$q\tests\alu\$op.comp" "$out\alu\$op.spv"
}
Spv "$q\tests\workgroup_id.comp" "$out\workgroup_id.spv"
foreach ($c in 'if1', 'nested', 'loop4', 'ifstore', 'loopvar') { Spv "$q\tests\cfg\$c.comp" "$out\cfg\$c.spv" }
foreach ($k in 0, 1, 2, 3, 4, 7, 8, 15, 16, 31, 32, 48, 63, 64, 65, 100) {
    $src = "$gen\k$k.comp"
    @"
#version 450
layout(local_size_x = 64) in;
layout(set=0,binding=0,std430) readonly buffer A { uint a[]; };
layout(set=0,binding=1,std430) readonly buffer B { uint b[]; };
layout(set=0,binding=2,std430) writeonly buffer C { uint c[]; };
void main(){ uint i = gl_LocalInvocationID.x; c[i] = a[i] + ${k}u; }
"@ | Set-Content -LiteralPath $src -Encoding ascii
    Spv $src "$out\konst\k$k.spv"
}

$files = Get-ChildItem $out -Recurse -File | Where-Object { $_.DirectoryName -ne $gen }
"built $($files.Count) files, failures=$failed"
$files | ForEach-Object { "{0}  {1}" -f (Get-FileHash $_.FullName).Hash.Substring(0, 16), $_.FullName.Substring($out.Length + 1) } |
    Set-Content -LiteralPath "$out\hashes.txt" -Encoding ascii
if ($failed) { exit 1 }
