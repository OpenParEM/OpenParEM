#include <windows.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdint>

/* courtesy of Google Gemini

• All Physical Cores Unlocked, Zero SMT Contention: Your GUI starts with mpiexec -n 1, and any child solver it spawns (e.g., mpiexec -n 7) inherits the full physical-core bitmask (equivalent to 0x5555 on an 8-core/16-thread CPU).
• Automatic P-Core Prioritization by Windows Scheduler: Because Windows' Thread Director / kernel scheduler natively schedules active compute threads onto higher EfficiencyClass cores (P-cores) before spilling over onto lower EfficiencyClass cores (E-cores)—and because the affinity mask blocks all secondary SMT/Hyper-Threading siblings—a spawned np=7 job will automatically run on 7 P-cores first, and only spill onto E-cores if np exceeds your P-core count.
• Non-Blocking GUI Launch: Removed WaitForSingleObject so the wrapper exits cleanly immediately after launching OpenParEMg_bin.exe, matching your original wrapper's behavior.

*/


struct PhysicalCore {
    BYTE efficiencyClass;
    KAFFINITY firstThreadMask;
    int bitIndex;
};

// Builds an affinity mask containing one logical processor per physical core across the CPU,
// ordered from highest EfficiencyClass (P-cores) to lowest (E-cores).
bool CalculateAffinityMask(DWORD_PTR& outMask, std::wstring& errorMsg) {
    DWORD len = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &len);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
        errorMsg = L"Failed to query processor core topology.";
        return false;
    }

    std::vector<uint8_t> buffer(len);
    auto info = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data());
    if (!GetLogicalProcessorInformationEx(RelationProcessorCore, info, &len)) {
        errorMsg = L"Failed to retrieve processor core topology.";
        return false;
    }

    std::vector<PhysicalCore> cores;
    bool groupAssigned = false;
    WORD targetGroup = 0;

    uint8_t* ptr = buffer.data();
    while (ptr < buffer.data() + len) {
        auto current = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(ptr);
        if (current->Relationship == RelationProcessorCore) {
            for (WORD g = 0; g < current->Processor.GroupCount; ++g) {
                WORD group = current->Processor.GroupMask[g].Group;
                KAFFINITY coreMask = current->Processor.GroupMask[g].Mask;

                if (!groupAssigned) {
                    targetGroup = group;
                    groupAssigned = true;
                } else if (group != targetGroup) {
                    continue;
                }

                if (coreMask != 0) {
                    KAFFINITY firstThreadBit = coreMask & (~coreMask + 1);
                    int bitIdx = 0;
                    KAFFINITY temp = firstThreadBit;
                    while (temp >>= 1) {
                        bitIdx++;
                    }
                    cores.push_back({
                        current->Processor.EfficiencyClass,
                        firstThreadBit,
                        bitIdx
                    });
                }
            }
        }
        ptr += current->Size;
    }

    if (cores.empty()) {
        errorMsg = L"Unable to determine a valid processor affinity mask.";
        return false;
    }

    // Sort P-cores (higher EfficiencyClass) before E-cores
    std::sort(cores.begin(), cores.end(), [](const PhysicalCore& a, const PhysicalCore& b) {
        if (a.efficiencyClass != b.efficiencyClass) {
            return a.efficiencyClass > b.efficiencyClass;
        }
        return a.bitIndex < b.bitIndex;
    });

    // Include one logical thread for EVERY physical core so spawned child jobs (e.g., np=7)
    // inherit access to all physical cores without SMT/Hyper-Threading contention.
    DWORD_PTR finalMask = 0;
    for (const auto& core : cores) {
        finalMask |= static_cast<DWORD_PTR>(core.firstThreadMask);
    }

    outMask = finalMask;
    return true;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    DWORD_PTR affinityMask = 0;
    std::wstring errorMsg;
    if (!CalculateAffinityMask(affinityMask, errorMsg)) {
        MessageBoxW(NULL, errorMsg.c_str(), L"OpenParEMg Affinity Error", MB_ICONERROR);
        return 1;
    }

    wchar_t exePath[MAX_PATH];
    GetModuleFileNameW(NULL, exePath, MAX_PATH);

    std::wstring dir(exePath);
    size_t pos = dir.find_last_of(L"\\/");
    dir = (pos != std::wstring::npos) ? dir.substr(0, pos + 1) : L"";

    // Launch GUI with -n 1 while allowing spawned MPI jobs to inherit all physical cores
    std::wstring cmd = L"mpiexec -n 1 \"" + dir + L"OpenParEMg_bin.exe\"";

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) {
        for (int i = 1; i < argc; ++i) {
            cmd += L" \"";
            for (const wchar_t* p = argv[i]; *p; ++p) {
                if (*p == L'"') cmd += L"\\\"";
                else cmd += *p;
            }
            cmd += L"\"";
        }
        LocalFree(argv);
    }

    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = {};

    if (!CreateProcessW(NULL, &cmd[0], NULL, NULL, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED, NULL, NULL, &si, &pi)) {
        MessageBoxW(NULL, L"Failed to launch OpenParEMg via mpiexec.\nEnsure Microsoft MPI is installed and on your PATH.", L"OpenParEMg Launch Error", MB_ICONERROR);
        return 1;
    }

    SetProcessAffinityMask(pi.hProcess, affinityMask);
    ResumeThread(pi.hThread);

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return 0;
}


