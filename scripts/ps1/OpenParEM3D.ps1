# PowerShell wrapper for OpenParEM3D_bin.exe with automatic physical-core affinity
# Courtesy of Google Gemini

$targetExe = "OpenParEM3D.exe"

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
# Argument parsing: extract -np N or -n N (default = 1), keep remaining args
# --------------------------------------------------------------------------
[int]$numProc = 1
$passThroughArgs = New-Object System.Collections.Generic.List[string]

for ($i = 0; $i -lt $args.Count; $i++) {
    $arg = [string]$args[$i]
    if ($arg -eq "-np" -or $arg -eq "-n") {
        if (($i + 1) -ge $args.Count) {
            Write-Host "ERROR: Missing processor count after `"$arg`"." -ForegroundColor Red
            exit 1
        }
        [int]$parsed = 0
        if (-not [int]::TryParse([string]$args[$i + 1], [ref]$parsed) -or $parsed -le 0) {
            Write-Host "ERROR: Processor count (`"$($args[$i + 1])`") must be a positive integer." -ForegroundColor Red
            exit 1
        }
        $numProc = $parsed
        $i++ # Skip the count token so it is not forwarded to $targetExe
    } else {
        $passThroughArgs.Add($arg)
    }
}

# --------------------------------------------------------------------------
# Compute CPU affinity mask (physical cores only, P-cores first)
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

# --------------------------------------------------------------------------
# Run mpiexec with inherited process affinity
# --------------------------------------------------------------------------
$groupsUsed = @($selectedCores | Select-Object -ExpandProperty Group -Unique)

# Quote any pass-through arguments containing spaces for cmd.exe
$quotedPassArgs = ($passThroughArgs | ForEach-Object {
    if ($_ -match '\s') { "`"$_`"" } else { $_ }
}) -join " "

if ($groupsUsed.Count -eq 1) {
    [uint64]$mask = 0
    foreach ($core in $selectedCores) {
        $mask = $mask -bor ([uint64]1 -shl $core.BitIndex)
    }
    $hexMask = "{0:X}" -f $mask
    Write-Host ("OpenParEM3D: Pinning {0} rank(s) to {1} physical core(s) [Group {2}, Mask: 0x{3}]" -f $numProc, $selectedCores.Count, $groupsUsed[0], $hexMask)
    cmd.exe /c "start /wait /b /affinity $hexMask mpiexec -n $numProc $targetExe $quotedPassArgs"
} else {
    Write-Host ("OpenParEM3D: Running {0} rank(s) across {1} Processor Groups (>64 logical threads detected)." -f $numProc, $groupsUsed.Count)
    & mpiexec -n $numProc $targetExe @passThroughArgs
}

exit $LASTEXITCODE

