# PowerShell script to run the OpenParEM regression suite

$testCaseFile = "regression_case_list.txt"
$regressionResultsFile = "regression_results.csv"
$currentDirectory = (Get-Location).Path
$simulator = ""

# start time
$startTime = Get-Date

# --------------------------------------------------------------------------
# remove lock files
# --------------------------------------------------------------------------

Get-ChildItem -Path . -Filter ".*.lock" -Recurse -Force -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue

# --------------------------------------------------------------------------
# input processing
# --------------------------------------------------------------------------

# check for arguments
if ($args.Count -gt 0) {
    Write-Host "ERROR: command line arguments provided" -ForegroundColor Red
    exit 1
}

# --------------------------------------------------------------------------
# data processing
# --------------------------------------------------------------------------

# see if the list of projects to process exists
if (-not (Test-Path -Path $testCaseFile -PathType Leaf)) {
    Write-Host "ERROR: Test case list file `"$testCaseFile`" does not exist." -ForegroundColor Red
    exit 1
}

# save the old data just in case
if (Test-Path -Path $regressionResultsFile -PathType Leaf) {
    Write-Host "#Moving $regressionResultsFile to $regressionResultsFile.archive"
    Write-Host ""
    Move-Item -Path $regressionResultsFile -Destination "${regressionResultsFile}.archive" -Force
}

$resultsFullPath = Join-Path -Path $currentDirectory -ChildPath $regressionResultsFile

# loop for each line in testCaseFile and process
foreach ($rawLine in Get-Content -Path $testCaseFile) {
    $line = $rawLine.Trim()

    # skip on blank line
    if ([string]::IsNullOrWhiteSpace($line)) {
        continue
    }

    # skip on comment
    if ($line.StartsWith("#")) {
        continue
    }

    # first non-comment line must be simulator type
    if ($line -eq "OpenParEM2D") {
        $simulator = "OpenParEM2D"
        continue
    }

    if ($line -eq "OpenParEM3D") {
        $simulator = "OpenParEM3D"
        continue
    }

    if ($line -eq "builder") {
        $simulator = "builder"
        continue
    }

    # parse line for parameters (splits at the last space)
    $lastSpaceIndex = $line.LastIndexOf(" ")
    if ($lastSpaceIndex -gt 0) {
        $project = $line.Substring(0, $lastSpaceIndex).Trim()
        $numProc = $line.Substring($lastSpaceIndex + 1).Trim()
    } else {
        $project = $line
        $numProc = ""
    }

    $projectPath = [System.IO.Path]::GetDirectoryName($project)
    $projectName = [System.IO.Path]::GetFileName($project)
    $rootName    = [System.IO.Path]::GetFileNameWithoutExtension($projectName)

    # add some labeling to help find things if necessary
    Write-Host "#Executing $project"
    Add-Content -Path $resultsFullPath -Value "#$line"

    # change to the project directory (if a subdirectory was specified)
    if (-not [string]::IsNullOrEmpty($projectPath)) {
        Set-Location -Path $projectPath
    }

    # process
    if ($simulator -eq "OpenParEM2D") {
        $null | & process2D_sh.cmd $projectName $numProc
        $resultFile = "${rootName}_test_test_results.csv"
        if (Test-Path -Path $resultFile -PathType Leaf) {
            Get-Content -Path $resultFile | Add-Content -Path $resultsFullPath
        } else {
            Write-Host "ERROR: file $resultFile does not exist." -ForegroundColor Red
        }
    }

    if ($simulator -eq "OpenParEM3D") {
        $null | & process3D_sh.cmd $projectName $numProc
        $resultFile = "${rootName}_test_results.csv"
        if (Test-Path -Path $resultFile -PathType Leaf) {
            Get-Content -Path $resultFile | Add-Content -Path $resultsFullPath
        } else {
            Write-Host "ERROR: file $resultFile does not exist." -ForegroundColor Red
        }
    }

    if ($simulator -eq "builder") {
        & builder_test $projectName | Add-Content -Path $resultsFullPath
    }

    # reset back to the working directory
    Set-Location -Path $currentDirectory
    Write-Host ""
}

# finish up with elapsed time
$endTime = Get-Date
$elapsed = [int][Math]::Floor(($endTime - $startTime).TotalSeconds)
Write-Host "Regression elapsed time (s): $elapsed"

exit 0

