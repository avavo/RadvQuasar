param([Parameter(Mandatory=$true)][string]$OutputDirectory,
    [ValidateSet(16,17,32)][int]$OutputIndex=16,
    [switch]$AddOne,
    [switch]$SsboRead,
    [ValidateSet(0,1,2,4,63,64,1023,1024,1025,1026,8192,16383,16384,32768)][int]$InputIndex=0,
    [ValidateSet(65536,131072,262144)][int]$DataBytes=65536,
    [switch]$SlotStride16,
    [switch]$AddTwo,
    [ValidateSet(0,64,65,66)][int]$AddConstant=0,
    [string]$AddLiteral='',
    [string]$Ndk="$env:LOCALAPPDATA\Android\Sdk\ndk\27.0.12077973")
$ErrorActionPreference='Stop'
if ($InputIndex -ge $DataBytes/4) { throw 'Input outside data BO' }
if ($DataBytes -ne 65536 -and (!$SsboRead -or !$AddOne)) { throw 'Larger data BO experiment requires SSBO AddOne' }
if ($SlotStride16 -and (!$SsboRead -or !$AddOne -or $InputIndex -ne 4 -or $OutputIndex -ne 16)) {
    throw 'SlotStride16 requires SSBO AddOne, physical input DWORD4 and output DWORD16'
}
if($AddOne -and $AddTwo) {throw 'Select only one arithmetic variant'}
if($AddConstant -and ($AddOne -or $AddTwo)) {throw 'Select only one arithmetic variant'}
if($AddLiteral -and ($AddOne -or $AddTwo -or $AddConstant)) {throw 'Select only one arithmetic variant'}
if($AddLiteral -and $AddLiteral -notmatch '^[0-9]+$') {throw 'AddLiteral must be an unsigned decimal uint32'}
if($AddLiteral) { $literalValue=[uint64]$AddLiteral; if($literalValue -gt [uint64][uint32]::MaxValue) {throw 'AddLiteral exceeds uint32'} }
$project=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if(Test-Path -LiteralPath $OutputDirectory) {throw 'Choose a fresh output directory'}
$null=New-Item -ItemType Directory -Path $OutputDirectory
$out=(Resolve-Path $OutputDirectory).Path
$tc=Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64'
$uapi=(Resolve-Path (Join-Path $project '../vendor/SM-S926B-opensource/SM-S926B_16_Opensource/Kernel/kernel/include/uapi/drm')).Path
$argsBase=@('--target=aarch64-linux-android34',"--sysroot=$tc/sysroot",'-std=c11','-O2','-g','-Wall','-Wextra','-Werror',"-I$uapi")
$argsBase+="-DSGPU_REFERENCE_DATA_BYTES=$DataBytes"
$shaderDefines=@("-DOUTPUT_INDEX=$OutputIndex")
if ($SlotStride16) { $shaderDefines+='-DSSBO_STRIDE16=1' }
if ($SsboRead) {
    if ((!$AddOne -and !$AddTwo) -or $AddConstant -or $AddLiteral) { throw 'SSBO experiment requires -AddOne or -AddTwo' }
    $shaderDefines+=@('-DSSBO_READ=1',"-DINPUT_INDEX=$InputIndex")
    $argsBase+=@('-DSGPU_REFERENCE_SSBO_READ=1',"-DINPUT_INDEX=$InputIndex")
}
if($AddOne) {$shaderDefines+='-DADD_ONE=1'}
if($AddTwo) {$shaderDefines+='-DADD_TWO=1'}
if($AddConstant) {$shaderDefines+="-DADD_CONSTANT=$AddConstant"}
if($AddLiteral) {$shaderDefines+="-DADD_LITERAL=$AddLiteral"}
& "$Ndk/shader-tools/windows-x86_64/glslc.exe" --target-env=vulkan1.0 @shaderDefines (Join-Path $project 'tests/reference.comp') -o "$out/reference.spv"
if($LASTEXITCODE){throw 'Shader compilation failed'}
& "$Ndk/shader-tools/windows-x86_64/spirv-val.exe" --target-env vulkan1.0 "$out/reference.spv"
if($LASTEXITCODE){throw 'SPIR-V validation failed'}
& "$Ndk/shader-tools/windows-x86_64/spirv-dis.exe" "$out/reference.spv" -o "$out/reference.spvasm"
& "$tc/bin/clang.exe" @argsBase -fPIE -pie (Join-Path $project 'tools/sgpu-vulkan-reference.c') -lvulkan '-Wl,-z,max-page-size=16384' -o "$out/sgpu-vulkan-reference"
if($LASTEXITCODE){throw 'Reference build failed'}
& "$tc/bin/clang.exe" @argsBase -fPIC -shared (Join-Path $project 'tools/sgpu-capture-ioctl.c') '-Wl,-z,max-page-size=16384' -o "$out/libsgpu-capture.so"
if($LASTEXITCODE){throw 'Capture build failed'}
foreach($src in @('tools/sgpu-vulkan-reference.c','tools/sgpu-capture-ioctl.c','tests/reference.comp')) {Copy-Item -LiteralPath (Join-Path $project $src) -Destination $out}
@{compiler=(& "$tc/bin/clang.exe" --version); flags=$argsBase; outputIndex=$OutputIndex; addOne=[bool]$AddOne; addTwo=[bool]$AddTwo; addConstant=$AddConstant; addLiteral=$AddLiteral; shaderDefines=$shaderDefines;
    files=@(Get-ChildItem -LiteralPath $out -File | Get-FileHash)
} | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath "$out/manifest.json" -Encoding utf8
