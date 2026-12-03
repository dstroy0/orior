# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational

# toolchain_where.ps1, dot-sourced by a script. Get-ToolchainPath <tool> [program] gives the path of a tool's program
# as this tree's imp finds it, with `imp file toolchains where`. That is on the PATH, or in the folder that the reader
# gave imp with `imp file toolchains use`. Where imp finds none, imp says how to give the folder, and the call gives
# $null. ui/cli/toolchain_where.sh is the same call for bash.
#
#     . (Join-Path $PSScriptRoot "..\..\ui\cli\toolchain_where.ps1")
#     $nvcc = Get-ToolchainPath cuda

$ToolchainWhereTop = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)

# the imp of this tree, built for this machine, as ui/cli/build.sh names it
function Get-ToolchainImp {
    $name = "imp"
    foreach ($line in Get-Content (Join-Path $ToolchainWhereTop "bin_names.tsv")) {
        $fields = $line -split "`t"
        if (($fields.Count -gt 1) -and ($fields[0] -eq "cli")) {
            $name = $fields[1]
        }
    }
    return Join-Path $ToolchainWhereTop "build\cli\x86_64-pc-windows-msvc\$name.exe"
}

function Get-ToolchainPath([string]$Tool, [string]$Program = "") {
    $imp = Get-ToolchainImp
    if (-not (Test-Path $imp)) {
        [Console]::Error.WriteLine("  no $Tool is looked up: this tree has no imp built (harness.py build cli)")
        return $null
    }
    $words = @("file", "toolchains", "where", $Tool)
    if ($Program) {
        $words += $Program
    }
    $found = & $imp @words
    if ($LASTEXITCODE -ne 0) {
        [Console]::Error.WriteLine("  harness.py doctor names each toolchain that is missing, and how to get it")
        return $null
    }
    return ($found | Select-Object -First 1)
}

# The vcvars64.bat of the MSVC whose cl imp finds. A toolset's cl is VC\Tools\MSVC\<version>\bin\Hostx64\x64\cl.exe.
# Its vcvars64.bat is VC\Auxiliary\Build\vcvars64.bat, six folders up and two down
function Get-ToolchainVcvars {
    $cl = Get-ToolchainPath msvc cl
    if (-not $cl) {
        return $null
    }
    $vc = $cl
    foreach ($step in 1..6) {
        $vc = Split-Path -Parent $vc
    }
    $vcvars = Join-Path $vc "Auxiliary\Build\vcvars64.bat"
    if (-not (Test-Path $vcvars)) {
        [Console]::Error.WriteLine("  the MSVC at $cl has no vcvars64.bat at $vcvars")
        return $null
    }
    return $vcvars
}
