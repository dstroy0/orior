# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational

# toolchain_where.ps1, dot-sourced by a script. Get-ToolchainPath <tool> [program] gives the path of a tool's program.
# The call looks on the PATH first, then in the folders of toolchain_folders.tsv. Where neither has it, the call says so
# and gives $null. utils/tools/toolchain_where.sh is the same call for bash.
#
#     . (Join-Path $PSScriptRoot "..\tools\toolchain_where.ps1")
#     $nvcc = Get-ToolchainPath cuda

$ToolchainWhereTable = Join-Path $PSScriptRoot "toolchain_folders.tsv"

function Get-ToolchainPath([string]$Tool, [string]$Program = "") {
    $rows = @(Get-Content $ToolchainWhereTable | ForEach-Object { , ($_ -split "`t") } |
            Where-Object { ($_.Count -eq 4) -and ($_[0] -eq $Tool) -and ($_[1] -eq "windows") })
    if (-not $Program) {
        $Program = if ($rows.Count) { $rows[0][2] } else { $Tool }
    }
    $command = Get-Command "$Program.exe" -CommandType Application -ErrorAction Ignore | Select-Object -First 1
    if ($command) {
        return $command.Source
    }
    foreach ($row in $rows) {
        $folder = $row[3]
        if ($folder.StartsWith('$')) {
            $name, $rest = $folder.Substring(1) -split "/", 2
            $value = [Environment]::GetEnvironmentVariable($name)
            if (-not $value) {
                continue
            }
            $folder = "$value/$rest"
        }
        # the newest version, where a star stands for one
        $found = Get-Item "$folder/$Program.exe" -ErrorAction Ignore |
            Sort-Object { [regex]::Replace($_.FullName, "\d+", { $args[0].Value.PadLeft(8, "0") }) } |
            Select-Object -Last 1
        if ($found) {
            return $found.FullName
        }
    }
    Write-Host "  no $Program of $Tool is on the PATH, or in a folder of utils/tools/toolchain_folders.tsv"
    return $null
}

# The vcvars64.bat of the MSVC whose cl the lookup finds. A toolset's cl is
# VC\Tools\MSVC\<version>\bin\Hostx64\x64\cl.exe.
# Its vcvars64.bat is VC\Auxiliary\Build\vcvars64.bat, seven folders up and three down
function Get-ToolchainVcvars {
    $cl = Get-ToolchainPath msvc cl
    if (-not $cl) {
        return $null
    }
    $vc = $cl
    foreach ($step in 1..7) {
        $vc = Split-Path -Parent $vc
    }
    $vcvars = Join-Path $vc "Auxiliary\Build\vcvars64.bat"
    if (-not (Test-Path $vcvars)) {
        Write-Host "  the MSVC at $cl has no vcvars64.bat at $vcvars"
        return $null
    }
    return $vcvars
}
