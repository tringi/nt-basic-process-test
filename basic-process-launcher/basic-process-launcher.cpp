#include <Windows.h>
#include <cstdio>

struct BpModule {
    HANDLE handle;
    const wchar_t * basename;
};
struct BpAttr {
    DWORD version;
    DWORD flags;
    DWORD n;
    DWORD alignment;
    BpModule * modules;
};

int main () {
    char attr [128] {};
    SIZE_T attrlistsize = sizeof attr;

    STARTUPINFOEX si {};
    si.StartupInfo.cb = sizeof si;
    si.lpAttributeList = reinterpret_cast <LPPROC_THREAD_ATTRIBUTE_LIST> (attr);

    SetLastError (0);

    if (InitializeProcThreadAttributeList (si.lpAttributeList, 1, 0, &attrlistsize)) {
        
        BpAttr bp = {
            0,0,0,0,
            NULL
        };

        int ProcThreadAttributeBasicProcess = 37;
        if (!UpdateProcThreadAttribute (si.lpAttributeList, 0,
                                        ProcThreadAttributeValue (ProcThreadAttributeBasicProcess, FALSE, TRUE, FALSE),
                                        &bp, sizeof bp, NULL, NULL)) {

            std::printf ("UpdateProcThreadAttribute failed: %lu\n", GetLastError ());
        }
    } else {
        std::printf ("InitializeProcThreadAttributeList failed: %lu\n", GetLastError ());
    }

    wchar_t cmdline [256] = L"basic-process.exe A";

    PROCESS_INFORMATION pi {};
    if (CreateProcess (L"basic-process.exe", cmdline, NULL, NULL, FALSE,
                       NORMAL_PRIORITY_CLASS | EXTENDED_STARTUPINFO_PRESENT, NULL,
                       NULL, &si.StartupInfo, &pi)) {

        std::printf ("Started!\nWaiting... ");
        WaitForSingleObject (pi.hProcess, INFINITE);

        DWORD code = 0;
        GetExitCodeProcess (pi.hProcess, &code);
        std::printf ("\nExit code: %08lx\n", code);

        CloseHandle (pi.hProcess);
        CloseHandle (pi.hThread);
    } else {
        std::printf ("CreateProcess failed: %lu\n", GetLastError ());
    }

    return (int) GetLastError ();
}
