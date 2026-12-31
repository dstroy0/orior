# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Builds bench_cuda and bench_keyhole against the device arm of examples/miner into build/bench, and runs one.
#
# Run utils/bench/bench_cuda.ps1 to build both and run bench_cuda.
# Run utils/bench/bench_cuda.ps1 keyhole to build both and run bench_keyhole. The arguments after the
# word keyhole go to bench_keyhole.

$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$top = Split-Path -Parent (Split-Path -Parent $here)
$out = Join-Path $top "build\bench"

foreach ($driver in @("bench", "keyhole")) {
    & bash (Join-Path $top "examples/miner/build_miner.sh") $driver
    if ($LASTEXITCODE -ne 0) { Write-Error "the build of $driver failed"; exit $LASTEXITCODE }
}

$run = "bench_cuda"
$rest = @()
if (($args.Count -gt 0) -and ($args[0] -eq "keyhole")) {
    $run = "bench_keyhole"
    $rest = @($args | Select-Object -Skip 1)
}
Push-Location $out
try {
    & (Join-Path $out "$run.exe") @rest
    $code = $LASTEXITCODE
}
finally {
    Pop-Location
}
exit $code
