# Conversion of the Bourne shell script courtesy of Google Gemini

# PowerShell script to process 2D projects
$cleanup = $true
# $cleanup = $false

# --------------------------------------------------------------------------
# input processing
# --------------------------------------------------------------------------

# check for no arguments
if ($args.Count -eq 0) {
    Write-Host "ERROR: process2D.ps1 missing command line arguments" -ForegroundColor Red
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
    Write-Host "ERROR: process2D.ps1 has too many arguments." -ForegroundColor Red
    exit 1
}

# validate that numProc is a positive integer
[int]$numProc = 0
if (-not [int]::TryParse($args[1], [ref]$numProc) -or $numProc -le 0) {
    Write-Host "ERROR: The number of processors (`"$($args[1])`") must be a positive integer." -ForegroundColor Red
    exit 1
}

# see if there are field points called out (exact word match)
$matches = Select-String -Path $projectFile -Pattern "\bfield\.point\b"
$hasFields = ($matches.Count -gt 0)

# delete old files to ensure no stale data if something goes wrong
Remove-Item -Force -ErrorAction SilentlyContinue "${projectName}_results.csv"
Remove-Item -Force -ErrorAction SilentlyContinue "${projectName}_fields.csv"
Remove-Item -Force -ErrorAction SilentlyContinue "${projectName}_test_cases.csv"
Remove-Item -Force -ErrorAction SilentlyContinue "${projectName}_test_results.csv"
Remove-Item -Force -ErrorAction SilentlyContinue "${projectName}_test_results.log"

# create a temporary project file
$testProjectFile = "${projectName}_test.proj"
Copy-Item -Path $projectFile -Destination $testProjectFile -Force

if (-not (Test-Path -Path $testProjectFile -PathType Leaf)) {
    Write-Host "ERROR: Failed to create the temporary project file `"$testProjectFile`"." -ForegroundColor Red
    exit 1
}

$testProjectName = [System.IO.Path]::GetFileNameWithoutExtension($testProjectFile)

# add test control
Add-Content -Path $testProjectFile -Value "test.create.cases true"
Add-Content -Path $testProjectFile -Value "test.show.audit true"
Add-Content -Path $testProjectFile -Value "test.show.detailed.cases false"

# run the job
Write-Host "process2D.ps1: mpiexec_OpenParEM2D -n $numProc $testProjectFile"
& mpiexec_OpenParEM2D -n $numProc $testProjectFile

# check for files
if (-not (Test-Path -Path "${testProjectName}_results.csv" -PathType Leaf)) {
    Write-Host "ERROR: File `"${testProjectName}_results.csv`" is missing." -ForegroundColor Red
    exit 1
}

if ($hasFields -and -not (Test-Path -Path "${testProjectName}_fields.csv" -PathType Leaf)) {
    Write-Host "ERROR: File `"${testProjectName}_fields.csv`" is missing." -ForegroundColor Red
    exit 1
}

$hasExactCases = Test-Path -Path "${projectName}_exact_test_cases.csv" -PathType Leaf
$hasDerivedCases = Test-Path -Path "${projectName}_derived_test_cases.csv" -PathType Leaf

# create the final test case file
$hasCases = $false
if ($hasExactCases) {
    Get-Content "${projectName}_exact_test_cases.csv" | Set-Content "${projectName}_test_cases.csv"
    $hasCases = $true
    if ($hasDerivedCases) {
        Get-Content "${projectName}_derived_test_cases.csv" | Add-Content "${projectName}_test_cases.csv"
    }
} elseif ($hasDerivedCases) {
    Get-Content "${projectName}_derived_test_cases.csv" | Set-Content "${projectName}_test_cases.csv"
    $hasCases = $true
}

# run the tests
if ($hasCases) {
    $currentDir = (Get-Location).Path
    if ($hasFields) {
        Write-Host "process2D.ps1: process2D $testProjectFile ${projectName}_test_cases.csv ${testProjectName}_results.csv ${testProjectName}_fields.csv > ${testProjectName}_results.log"
        & process2D $testProjectFile "${projectName}_test_cases.csv" "${testProjectName}_results.csv" "${testProjectName}_fields.csv" > "${testProjectName}_results.log"
    } else {
        Write-Host "process2D.ps1: process2D $testProjectFile ${projectName}_test_cases.csv ${testProjectName}_results.csv > ${testProjectName}_results.log"
        & process2D $testProjectFile "${projectName}_test_cases.csv" "${testProjectName}_results.csv" > "${testProjectName}_results.log"
    }
    
    $retVal = $LASTEXITCODE
    if ($retVal -eq 1) {
        Write-Host "ERROR: At least one regression test failed to evaluate for project $currentDir\$projectFile." -ForegroundColor Red
    } elseif ($retVal -eq 2) {
        Write-Host "WARNING: At least one regression test failed its error limit for project $currentDir\$projectFile." -ForegroundColor Yellow
    }
} else {
    Write-Host "ERROR: No test cases to run." -ForegroundColor Red
    exit 1
}

# clean up
if ($cleanup) {
    Remove-Item -Force -ErrorAction SilentlyContinue $testProjectFile
}

exit 0

