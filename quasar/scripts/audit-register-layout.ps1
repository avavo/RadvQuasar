param(
    [Parameter(Mandatory)] [string]$MesaRegisters,   # src/amd/registers
    [Parameter(Mandatory)] [string]$SamsungMask,     # gc_10_4_0_sh_mask_m2.h
    [Parameter(Mandatory)] [string]$OutDir
)
# For every register/field whose bit layout differs between Mesa's GFX10.3 and
# GFX11 databases, report which of the two the Xclipse 940's own kernel header
# (MGFX2) agrees with. Masks only: enum values are not in the Samsung header.
$ErrorActionPreference = 'Stop'

function Load-Mesa($path) {
    $j = Get-Content $path -Raw | ConvertFrom-Json
    $regs = @{}
    foreach ($m in $j.register_mappings) {
        if ($regs.ContainsKey($m.name)) { continue }
        $t = $j.register_types.($m.type_ref)
        $fields = @{}
        if ($t -and $t.fields) {
            foreach ($f in $t.fields) {
                $lo = [int]$f.bits[0]; $hi = [int]$f.bits[1]
                $mask = [uint64]0
                for ($b = $lo; $b -le $hi; $b++) { $mask = $mask -bor ([uint64]1 -shl $b) }
                $fields[$f.name] = @{ Mask = $mask; Enum = $f.enum_ref }
            }
        }
        $regs[$m.name] = @{ Fields = $fields; Offset = [int64]$m.map.at; Space = $m.map.to }
    }
    return @{ Regs = $regs; Enums = $j.enums }
}

$g103 = Load-Mesa (Join-Path $MesaRegisters 'gfx103.json')
$g11  = Load-Mesa (Join-Path $MesaRegisters 'gfx11.json')

# Samsung: #define REG__FIELD_MASK 0x...L
$m2 = @{}
foreach ($line in [IO.File]::ReadLines($SamsungMask)) {
    if ($line -match '^#define\s+(\w+?)__(\w+)_MASK\s+0x([0-9A-Fa-f]+)L?') {
        $reg = $matches[1]; $field = $matches[2]; $mask = [Convert]::ToUInt64($matches[3], 16)
        if (-not $m2.ContainsKey($reg)) { $m2[$reg] = @{} }
        $m2[$reg][$field] = $mask
    }
}

$rows = [Collections.Generic.List[object]]::new()
$regSummary = [Collections.Generic.List[object]]::new()
foreach ($name in $m2.Keys) {
    if (-not ($g103.Regs.ContainsKey($name) -and $g11.Regs.ContainsKey($name))) { continue }
    $a = $g103.Regs[$name].Fields; $b = $g11.Regs[$name].Fields; $s = $m2[$name]
    $allFields = @($a.Keys) + @($b.Keys) | Sort-Object -Unique
    $toward11 = 0; $toward103 = 0; $neither = 0
    foreach ($f in $allFields) {
        $ma = if ($a.ContainsKey($f)) { $a[$f].Mask } else { $null }
        $mb = if ($b.ContainsKey($f)) { $b[$f].Mask } else { $null }
        if ($ma -eq $mb) { continue }                       # no GFX10.3/GFX11 ambiguity
        $ms = if ($s.ContainsKey($f)) { $s[$f] } else { $null }
        $verdict = if ($ms -eq $mb -and $ms -ne $ma) { 'GFX11' } elseif ($ms -eq $ma -and $ms -ne $mb) { 'GFX10_3' } else { 'NEITHER' }
        switch ($verdict) { 'GFX11' { $toward11++ } 'GFX10_3' { $toward103++ } default { $neither++ } }
        $fmt = { param($x) if ($null -eq $x) { '-' } else { '0x{0:X8}' -f $x } }
        $rows.Add([pscustomobject]@{
            Register = $name; Field = $f; Verdict = $verdict
            Gfx103 = & $fmt $ma; Gfx11 = & $fmt $mb; Xclipse940 = & $fmt $ms
            EnumRef = if ($b.ContainsKey($f)) { $b[$f].Enum } elseif ($a.ContainsKey($f)) { $a[$f].Enum } else { '' }
        })
    }
    if ($toward11 + $toward103 + $neither -gt 0) {
        $regSummary.Add([pscustomobject]@{
            Register = $name; Space = $g11.Regs[$name].Space; Offset = '0x{0:X6}' -f $g11.Regs[$name].Offset
            FieldsLikeGfx11 = $toward11; FieldsLikeGfx103 = $toward103; FieldsNeither = $neither
        })
    }
}

# Enum value differences GFX10.3 vs GFX11 (e.g. CACHE_NOA 1 vs 2), for the enums referenced above.
$enumRows = [Collections.Generic.List[object]]::new()
$enumNames = @($rows | Where-Object { $_.EnumRef } | ForEach-Object { $_.EnumRef }) | Sort-Object -Unique
foreach ($en in (@($g11.Enums.PSObject.Properties.Name) | Sort-Object -Unique)) {
    $e11 = $g11.Enums.$en; $e103 = $g103.Enums.$en
    if (-not $e103) { continue }
    $v103 = @{}; foreach ($x in $e103.entries) { $v103[$x.name] = $x.value }
    foreach ($x in $e11.entries) {
        if ($v103.ContainsKey($x.name) -and $v103[$x.name] -ne $x.value) {
            $enumRows.Add([pscustomobject]@{ Enum = $en; Entry = $x.name; Gfx103 = $v103[$x.name]; Gfx11 = $x.value })
        }
    }
}

New-Item -ItemType Directory -Force $OutDir | Out-Null
$rows | Sort-Object Register, Field | Export-Csv -NoTypeInformation -Delimiter "`t" (Join-Path $OutDir 'field-layout.tsv')
$regSummary | Sort-Object Register | Export-Csv -NoTypeInformation -Delimiter "`t" (Join-Path $OutDir 'register-summary.tsv')
$enumRows | Sort-Object Enum, Entry | Export-Csv -NoTypeInformation -Delimiter "`t" (Join-Path $OutDir 'enum-value-diffs.tsv')
"registers in Samsung header: $($m2.Count)"
"registers with a GFX10.3/GFX11 layout difference: $($regSummary.Count)"
"  fields like GFX11: $(@($rows | Where-Object Verdict -eq 'GFX11').Count)  like GFX10.3: $(@($rows | Where-Object Verdict -eq 'GFX10_3').Count)  neither: $(@($rows | Where-Object Verdict -eq 'NEITHER').Count)"
"enum entries whose value differs GFX10.3 vs GFX11: $($enumRows.Count)"
