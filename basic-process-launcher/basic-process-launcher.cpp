#include <Windows.h>
#include <cstdint>
#include <cstdio>
#include <cwchar>

struct BpModule {
    HANDLE handle; // NT section, not HMODULE
    const wchar_t * basename;
};
struct BpAttr {
    DWORD version; // 0
    DWORD flags; // no flags known
    DWORD n; // number of 'modules'
    BpModule * modules;
};

int main () {
    char attr [128] {};

    STARTUPINFOEX si {};
    si.StartupInfo.cb = sizeof si;
    si.lpAttributeList = reinterpret_cast <LPPROC_THREAD_ATTRIBUTE_LIST> (attr);
    si.StartupInfo.dwFlags |= STARTF_USESTDHANDLES;

    SECURITY_ATTRIBUTES saInheritable = { sizeof (SECURITY_ATTRIBUTES), NULL, TRUE };

    // pipes passed though stdio

    HANDLE hStdReadPipe = NULL;
    HANDLE hStdWritePipe = NULL;

    CreatePipe (&si.StartupInfo.hStdInput, &hStdWritePipe, &saInheritable, 0);
    CreatePipe (&hStdReadPipe, &si.StartupInfo.hStdOutput, &saInheritable, 0);

    // pipes passed via command line

    HANDLE hCmdLineInReadPipe = NULL;
    HANDLE hCmdLineInWritePipe = NULL;
    HANDLE hCmdLineOutReadPipe = NULL;
    HANDLE hCmdLineOutWritePipe = NULL;

    CreatePipe (&hCmdLineInReadPipe, &hCmdLineInWritePipe, &saInheritable, 0);
    CreatePipe (&hCmdLineOutReadPipe, &hCmdLineOutWritePipe, &saInheritable, 0);

    // shared memory

    auto hSection = CreateFileMapping (INVALID_HANDLE_VALUE, &saInheritable, PAGE_READWRITE | SEC_COMMIT, 0, 4096, NULL);
    if (!hSection) {
        std::printf ("CreateFileMapping INVALID_HANDLE_VALUE failed: %lu\n", GetLastError ());
    }

    // ben.dll

    HANDLE hBenDLLSection = NULL;
    HANDLE hBenDLL = CreateFile (L"C:\\Windows\\System32\\basicprocess\\ben.dll", GENERIC_READ | GENERIC_EXECUTE, 7, &saInheritable, OPEN_EXISTING, 0, NULL);
    if (hBenDLL != INVALID_HANDLE_VALUE) {

        hBenDLLSection = CreateFileMapping (hBenDLL, NULL, PAGE_EXECUTE_READ | SEC_IMAGE, 0, 0, NULL);
        if (!hBenDLLSection) {
            std::printf ("CreateFileMapping \"ben.dll\" failed: %lu\n", GetLastError ());
        }

        CloseHandle (hBenDLL);
    } else {
        std::printf ("CreateFile \"ben.dll\" failed: %lu\n", GetLastError ());
    }

    SetLastError (0);

    SIZE_T attrlistsize = sizeof attr;
    if (InitializeProcThreadAttributeList (si.lpAttributeList, 2, 0, &attrlistsize)) {
        
        // handles to inherit

        HANDLE hInherit [] = {
            si.StartupInfo.hStdInput,
            si.StartupInfo.hStdOutput,
            hCmdLineInReadPipe,
            hCmdLineOutWritePipe,
            hSection,
        };
        if (!UpdateProcThreadAttribute (si.lpAttributeList, 0,
                                        PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                        hInherit, sizeof hInherit, NULL, NULL)) {

            std::printf ("UpdateProcThreadAttribute (PROC_THREAD_ATTRIBUTE_HANDLE_LIST) failed: %lu\n", GetLastError ());
        }

        // parameters for basic process
        //  - empty is good enough for "bpdll.dll"-using process
        //  - we need to map in (NtCreateSection) "ben.dll" to run anything linking to it

        BpModule bpBenDLL;
        bpBenDLL.handle = hBenDLLSection;
        bpBenDLL.basename = L"ben.dll";

        BpAttr bp = {
            0,0,1, &bpBenDLL
        };

        int ProcThreadAttributeBasicProcess = 37;
        if (!UpdateProcThreadAttribute (si.lpAttributeList, 0,
                                        ProcThreadAttributeValue (ProcThreadAttributeBasicProcess, FALSE, TRUE, FALSE),
                                        &bp, sizeof bp, NULL, NULL)) {

            std::printf ("UpdateProcThreadAttribute (ProcThreadAttributeBasicProcess) failed: %lu\n", GetLastError ());
        }
    } else {
        std::printf ("InitializeProcThreadAttributeList failed: %lu\n", GetLastError ());
    }

    // pass numeric values of the handles via command line

    wchar_t cmdline [256];
    std::swprintf (cmdline, sizeof cmdline / sizeof cmdline [0],
                   L"basic-process.exe in:%llu out:%llu mmap:%llu",
                   (std::uintptr_t) hCmdLineInReadPipe, (std::uintptr_t) hCmdLineOutWritePipe, (std::uintptr_t) hSection);

    std::wprintf (L"Starting \"%s\"... ", cmdline);

    PROCESS_INFORMATION pi {};
    if (CreateProcess (L"basic-process.exe", cmdline, NULL, NULL, TRUE, // 'bInheritHandles' must be FALSE, if PROC_THREAD_ATTRIBUTE_HANDLE_LIST is not used
                       NORMAL_PRIORITY_CLASS | EXTENDED_STARTUPINFO_PRESENT, NULL,
                       NULL, &si.StartupInfo, &pi)) {

        // we can safely close these now

        CloseHandle (hBenDLLSection);
        CloseHandle (si.StartupInfo.hStdInput);
        CloseHandle (si.StartupInfo.hStdOutput);
        CloseHandle (hCmdLineInReadPipe);
        CloseHandle (hCmdLineOutWritePipe);

        std::printf ("\nStarted!\n");
        
        // write to both channels

        DWORD n;
        WriteFile (hStdWritePipe, "TestStdIn", 9, &n, NULL);
        WriteFile (hCmdLineInWritePipe, "TestCmdLineIn", 13, &n, NULL);

        // wait for basic process to exit

        std::printf ("Waiting for exit... ");
        WaitForSingleObject (pi.hProcess, INFINITE);

        DWORD code = 0;
        GetExitCodeProcess (pi.hProcess, &code);
        std::printf ("\nExit code: %08lx\n", code);

        // drain both channels

        char szStdReply [64];
        char szCmdLineReply [64];

        if (ReadFile (hStdReadPipe, szStdReply, sizeof szStdReply, &n, NULL)) {
            std::printf ("STDIO reply [%d]: \"%.*s\"\n", (int) n, (int) n, szStdReply);
        }
        if (ReadFile (hCmdLineOutReadPipe, szCmdLineReply, sizeof szCmdLineReply, &n, NULL)) {
            std::printf ("CMDLINE reply [%d]: \"%.*s\"\n", (int) n, (int) n, szCmdLineReply);
        }

        // show section content

        if (auto view = (const std::uint8_t *) MapViewOfFile (hSection, FILE_MAP_READ, 0, 0, 0)) {
            auto p = view;

            for (auto r = 0u; r != 16u; ++r) {
                for (auto s = 0u; s != 2u; ++s) {
                    for (auto w = 0u; w != 4; ++w) {
                        for (auto b = 0u; b != 4; ++b) {
                            std::printf ("%02X", *p++);
                        }
                        std::printf (" ");
                    }
                    std::printf (" ");
                }
                std::printf ("\n");
            }
        }

        CloseHandle (pi.hProcess);
        CloseHandle (pi.hThread);
    } else {
        std::printf ("CreateProcess failed: %lu\n", GetLastError ());
    }

    return (int) GetLastError ();
}
