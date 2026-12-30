# Conversion of the Bourne shell script courtesy of Google Gemini

# PowerShell script to process 3D projects

# --------------------------------------------------------------------------
# input processing
# --------------------------------------------------------------------------

# check for no arguments
if ($args.Count -eq 0) {
    Write-Host "ERROR: process3D.ps1 missing command line arguments" -ForegroundColor Red
    exit 1
}

$projectFile = $args[0]

# see if the provided file exists
if (Test-Path -Path $projectFile -PathType Leaf) {
    Write-Host "Processing project file `"$projectFile`"."
} else {
    Write-Host "ERROR: File `"$projectFile`" does not exist." -ForegroundColor Red
    exit 1
}

$projectName = [System.IO.Path]::GetFileNameWithoutExtension($projectFile)

# check the second argument
if ($args.Count -eq 1) {
    Write-Host "ERROR: The number of processors to use must be provided." -ForegroundColor Red
    exit 1
}

# check for too many arguments
if ($args.Count -gt 2) {
    Write-Host "ERROR: process3D.ps1 has too many arguments." -ForegroundColor Red
    exit 1
}

# validate that numProc is a positive integer
[int]$numProc = 0
if (-not [int]::TryParse($args[1], [ref]$numProc) -or $numProc -le 0) {
    Write-Host "ERROR: The number of processors (`"$($args[1])`") must be a positive integer." -ForegroundColor Red
    exit 1
}

# delete old files to ensure no stale data if something goes wrong
Remove-Item -Force -ErrorAction SilentlyContinue "${projectName}_results.csv"
Remove-Item -Force -ErrorAction SilentlyContinue "${projectName}_FarField_results.csv"
Remove-Item -Force -ErrorAction SilentlyContinue "${projectName}_results.log"

# run the job
Write-Host "process3D.ps1: mpiexec -n $numProc OpenParEM3D $projectFile"
& mpiexec -n $numProc OpenParEM3D $projectFile

# check for files
if (-not (Test-Path -Path "${projectName}_results.csv" -PathType Leaf)) {
    Write-Host "ERROR: File `"${projectName}_results.csv`" is missing." -ForegroundColor Red
    exit 1
}

$hasFarField = Test-Path -Path "${projectName}_FarField_results.csv" -PathType Leaf

# run the tests
$currentDir = (Get-Location).Path
if ($hasFarField) {
    Write-Host "process3D.ps1: process3D $projectFile ${projectName}_test_cases.csv ${projectName}_results.csv ${projectName}_FarField_results.csv > ${projectName}_results.log"
    & process3D $projectFile "${projectName}_test_cases.csv" "${projectName}_results.csv" "${projectName}_FarField_results.csv" > "${projectName}_results.log"
} else {
    Write-Host "process3D.ps1: process3D $projectFile ${projectName}_test_cases.csv ${projectName}_results.csv > ${projectName}_results.log"
    & process3D $projectFile "${projectName}_test_cases.csv" "${projectName}_results.csv" > "${projectName}_results.log"
}

$retVal = $LASTEXITCODE
if ($retVal -eq 1) {
    Write-Host "ERROR: At least one regression test failed its error limit for project $currentDir\$projectFile." -ForegroundColor Red
} elseif ($retVal -eq 2) {
    Write-Host "WARNING: At least one regression test failed its error limit for project $currentDir\$projectFile." -ForegroundColor Yellow
}

exit 0

