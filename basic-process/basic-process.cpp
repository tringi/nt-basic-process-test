#include <Windows.h>
#include <winternl.h>
#include <string_view>

using namespace std::literals;

HANDLE extract_handle_arg (const std::wstring_view & cmdline, const std::wstring_view & key) {
    auto index = cmdline.find (key);
    if (index != std::wstring_view::npos) {
        index += key.length ();

        std::intptr_t v = 0;
        while (index < cmdline.length () && cmdline [index] >= '0' && cmdline [index] <= '9') {
            v *= 10;
            v += cmdline [index] - '0';
            ++index;
        }

        return (HANDLE) v;
    }
    return NULL;
}

void Main (PEB * peb) {
    auto commandline = std::wstring_view (peb->ProcessParameters->CommandLine.Buffer, peb->ProcessParameters->CommandLine.Length / 2);
    long retval = 0xA000'0000;

    HANDLE hStdIn = peb->ProcessParameters->Reserved2 [2];
    HANDLE hStdOut = peb->ProcessParameters->Reserved2 [3];
    HANDLE hRead = extract_handle_arg (commandline, L" in:"sv);
    HANDLE hWrite = extract_handle_arg (commandline, L" out:"sv);
    HANDLE hSection = extract_handle_arg (commandline, L" mmap:"sv);

    if (hStdIn) retval |= 0x0100'0000;
    if (hStdOut) retval |= 0x0200'0000;

    char buffer [4096];

    DWORD n;
    if (hStdIn) {
        if (ReadFile (hStdIn, buffer, sizeof buffer, &n, NULL)) {
            retval |= n << 20;

            if (hStdOut) {
                if (WriteFile (hStdOut, (void *) "TestStdReply", 12, &n, NULL)) {
                    retval |= 0x0400'0000;
                } else {
                    retval |= GetLastError () & 0xFFFF;
                }
            }
        } else {
            retval |= GetLastError () & 0xFFFF;
        }
    }

    if (hRead) {
        if (ReadFile (hRead, buffer, sizeof buffer, &n, NULL)) {
            retval |= n << 16;

            if (hWrite) {
                if (WriteFile (hWrite, (void *) "TestCmdLineReply", 16, &n, NULL)) {
                    retval |= 0x0800'0000;
                } else {
                    retval |= GetLastError () & 0xFFFF;
                }
            }
        } else {
            retval |= GetLastError () & 0xFFFF;
        }
    }

    if (hSection) {
        if (auto view = MapViewOfFile (hSection, FILE_MAP_WRITE, 0, 0, 0)) {
            std::memcpy (view, (const void *) 0x7FFE0000, 4096); // copy KUSER_SHARED_DATA
            UnmapViewOfFile (view);
        }
    }

    Sleep (100);
    ExitProcess (retval | 0xF000'0000); // ben.dll
}
