# PowerShell script to run all OpenParEM regression suites

# start time
$startTime = Get-Date
$scriptsDir = (Get-Location).Path

# ----------------------------------------------------
# check that the script is being run from scripts
# ----------------------------------------------------

if (-not (Test-Path -Path "regression_suite.ps1" -PathType Leaf) -and
    -not (Test-Path -Path "regression_suite.bat" -PathType Leaf) -and
    -not (Test-Path -Path "regression_suite.exe" -PathType Leaf)) {
    Write-Host "ERROR: regression_suite must be run from the scripts directory" -ForegroundColor Red
    exit 1
}

# --------------------------------------------------------------------------
# input processing
# --------------------------------------------------------------------------

# check for arguments
if ($args.Count -gt 0) {
    Write-Host "ERROR: command line arguments provided" -ForegroundColor Red
    exit 1
}

# --------------------------------------------------------------------------
# remove lock files
# --------------------------------------------------------------------------

Set-Location -Path "..\regression"
$regressionRoot = (Get-Location).Path
$masterLog = Join-Path -Path $regressionRoot -ChildPath "regression.log"
$masterResults = Join-Path -Path $regressionRoot -ChildPath "regression_results.csv"

Get-ChildItem -Path . -Filter ".*.lock" -Recurse -Force -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue

# ----------------------------------------------------
# individual suites
# ----------------------------------------------------

# builder ###########################################

Set-Location -Path (Join-Path -Path $regressionRoot -ChildPath "builder")

Set-Content -Path $masterLog -Value @(
    "#--------------------------------------------",
    "# builder",
    "#--------------------------------------------"
)
& regression *>> $masterLog

Set-Content -Path $masterResults -Value @(
    "#--------------------------------------------",
    "# builder",
    "#--------------------------------------------"
)
if (Test-Path -Path "regression_results.csv" -PathType Leaf) {
    Get-Content -Path "regression_results.csv" | Add-Content -Path $masterResults
}

# OpenParEM2D #######################################

Set-Location -Path (Join-Path -Path $regressionRoot -ChildPath "OpenParEM2D")

Add-Content -Path $masterLog -Value @(
    "",
    "#--------------------------------------------",
    "# OpenParEM2D",
    "#--------------------------------------------"
)
& regression *>> $masterLog

Add-Content -Path $masterResults -Value @(
    "",
    "#--------------------------------------------",
    "# OpenParEM2D",
    "#--------------------------------------------"
)
if (Test-Path -Path "regression_results.csv" -PathType Leaf) {
    Get-Content -Path "regression_results.csv" | Add-Content -Path $masterResults
}

# OpenParEM3D #######################################

Set-Location -Path (Join-Path -Path $regressionRoot -ChildPath "OpenParEM3D")

Add-Content -Path $masterLog -Value @(
    "",
    "#--------------------------------------------",
    "# OpenParEM3D",
    "#--------------------------------------------"
)
& regression *>> $masterLog

Add-Content -Path $masterResults -Value @(
    "",
    "#--------------------------------------------",
    "# OpenParEM3D",
    "#--------------------------------------------"
)
if (Test-Path -Path "regression_results.csv" -PathType Leaf) {
    Get-Content -Path "regression_results.csv" | Add-Content -Path $masterResults
}

# OpenParEMg ########################################

Set-Location -Path (Join-Path -Path $regressionRoot -ChildPath "OpenParEMg")

Add-Content -Path $masterLog -Value @(
    "",
    "#--------------------------------------------",
    "# OpenParEMg regression",
    "#--------------------------------------------"
)
& OpenParEMg regression.opm *>> $masterLog

Add-Content -Path $masterLog -Value @(
    "",
    "#--------------------------------------------",
    "# OpenParEMg drawing stress test",
    "#--------------------------------------------"
)
& OpenParEMg stress_test.opm *>> $masterLog

Set-Location -Path (Join-Path -Path $regressionRoot -ChildPath "OpenParEM3D\WR90\straight\macro_build")

Add-Content -Path $masterLog -Value @(
    "",
    "#--------------------------------------------",
    "# OpenParEMg macro build stress test",
    "#--------------------------------------------"
)
& OpenParEMg straight.opm *>> $masterLog

# ----------------------------------------------------
# finish up with elapsed time
# ----------------------------------------------------

Set-Location -Path $regressionRoot
$endTime = Get-Date
$elapsed = [int][Math]::Floor(($endTime - $startTime).TotalSeconds)

Add-Content -Path $masterLog -Value @(
    "",
    "#--------------------------------------------",
    "Regression elapsed time (s): $elapsed"
)

# return to scripts directory
Set-Location -Path $scriptsDir

exit 0

