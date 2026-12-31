# Conversion of the Bourne shell script courtesy of Google Gemini
# This version include topology detection, restriction to P cores then E cores, processor pinning, and support for >64 logical processors.

# PowerShell script to process 2D projects
$cleanup = $true
# $cleanup = $false

# --------------------------------------------------------------------------
# CPU Topology Helper (Hybrid P/E-core & >64-thread aware)
# --------------------------------------------------------------------------
if (-not ([System.Management.Automation.PSTypeName]'OpenParEM.CpuTopology').Type) {
    Add-Type -TypeDefinition @"
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace OpenParEM {
    public class CpuTopology {
        [DllImport("kernel32.dll", SetLastError = true)]
        static extern bool GetLogicalProcessorInformationEx(int RelationshipType, IntPtr Buffer, ref uint ReturnedLength);

        public class CoreInfo {
            public ushort Group;
            public int BitIndex;
            public byte EfficiencyClass;
        }

        public static List<CoreInfo> GetPhysicalCores() {
            var cores = new List<CoreInfo>();
            uint len = 0;
            GetLogicalProcessorInformationEx(0, IntPtr.Zero, ref len);
            IntPtr ptr = Marshal.AllocHGlobal((int)len);
            try {
                if (GetLogicalProcessorInformationEx(0, ptr, ref len)) {
                    IntPtr current = ptr;
                    long end = ptr.ToInt64() + len;
                    while (current.ToInt64() < end) {
                        int size = Marshal.ReadInt32(current, 4);
                        byte efficiencyClass = Marshal.ReadByte(current, 9);
                        ushort groupCount = (ushort)Marshal.ReadInt16(current, 30);
                        for (int g = 0; g < groupCount; g++) {
                            int offset = 32 + (g * 16);
                            ulong mask = (ulong)Marshal.ReadIntPtr(current, offset).ToInt64();
                            ushort group = (ushort)Marshal.ReadInt16(current, offset + 8);
                            if (mask != 0) {
                                for (int bit = 0; bit < 64; bit++) {
                                    if ((mask & (1UL << bit)) != 0) {
                                        cores.Add(new CoreInfo { Group = group, BitIndex = bit, EfficiencyClass = efficiencyClass });
                                        break;
                                    }
                                }
                                break;
                            }
                        }
                        current = new IntPtr(current.ToInt64() + size);
                    }
                }
            } finally {
                Marshal.FreeHGlobal(ptr);
            }
            return cores;
        }
    }
}
"@
}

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

# --------------------------------------------------------------------------
# compute CPU affinity mask (physical cores only, P-cores first)
# --------------------------------------------------------------------------
$allPhysicalCores = [OpenParEM.CpuTopology]::GetPhysicalCores()
$uniqueClasses = @($allPhysicalCores | Select-Object -ExpandProperty EfficiencyClass -Unique)
$hasHybridCores = $uniqueClasses.Count -gt 1
$maxEfficiencyClass = ($uniqueClasses | Measure-Object -Maximum).Maximum

$sortedCores = $allPhysicalCores | Sort-Object -Property `
    @{Expression = "EfficiencyClass"; Descending = $true}, `
    @{Expression = "Group"; Descending = $false}, `
    @{Expression = "BitIndex"; Descending = $false}

if ($numProc -gt $sortedCores.Count) {
    Write-Host "WARNING: Requested $numProc processors, which exceeds the $($sortedCores.Count) physical cores available. Oversubscription will occur." -ForegroundColor Yellow
    $selectedCores = $sortedCores
} else {
    $selectedCores = @($sortedCores | Select-Object -First $numProc)
}

if ($hasHybridCores) {
    $pCoresUsed = @($selectedCores | Where-Object { $_.EfficiencyClass -eq $maxEfficiencyClass }).Count
    $eCoresUsed = $selectedCores.Count - $pCoresUsed
    $totalPCores = @($allPhysicalCores | Where-Object { $_.EfficiencyClass -eq $maxEfficiencyClass }).Count

    if ($eCoresUsed -gt 0) {
        Write-Host "WARNING: Using $pCoresUsed P-core(s) and $eCoresUsed E-core(s). For fastest runtime, try lowering the processor count to $totalPCores or fewer." -ForegroundColor Yellow
    }
}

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

# --------------------------------------------------------------------------
# run the job with inherited process affinity
# --------------------------------------------------------------------------
$groupsUsed = @($selectedCores | Select-Object -ExpandProperty Group -Unique)

if ($groupsUsed.Count -eq 1) {
    [uint64]$mask = 0
    foreach ($core in $selectedCores) {
        $mask = $mask -bor ([uint64]1 -shl $core.BitIndex)
    }
    $hexMask = "{0:X}" -f $mask
    Write-Host ("process2D.ps1: Pinning to {0} physical core(s) [Group {1}, Mask: 0x{2}]" -f $selectedCores.Count, $groupsUsed[0], $hexMask)
    Write-Host "process2D.ps1: mpiexec -n $numProc OpenParEM2D $testProjectFile"
    cmd.exe /c "start /wait /b /affinity $hexMask mpiexec -n $numProc OpenParEM2D `"$testProjectFile`""
} else {
    Write-Host ("process2D.ps1: Running across {0} physical core(s) spanning {1} Processor Groups (>64 logical threads detected)." -f $selectedCores.Count, $groupsUsed.Count)
    Write-Host "process2D.ps1: mpiexec -n $numProc OpenParEM2D $testProjectFile"
    & mpiexec -n $numProc OpenParEM2D $testProjectFile
}

# --------------------------------------------------------------------------
# check for files & run regression tests
# --------------------------------------------------------------------------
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

