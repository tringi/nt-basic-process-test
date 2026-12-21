#include <Windows.h>
#include <winternl.h>
#include <cstdint>

unsigned int wcs_starts_with (const wchar_t * a, const wchar_t * b) {
    auto i = 0u;
    while ((b [i] != L'\0') && (a [i] == b [i]))
        ++i;

    return (b [i] == L'\0') ? i : 0;
}
const wchar_t * wcs_find (const wchar_t * haystack, const wchar_t * needle) {
    while (*haystack) {
        if (auto n = wcs_starts_with (haystack, needle))
            return haystack + n;

        ++haystack;
    }
    return nullptr;
}

HANDLE extract_handle_arg (const wchar_t * cmdline, const wchar_t * key) {
    if (auto argument = wcs_find (cmdline, key)) {
        auto i = 0u;
        auto v = 0z;

        while (argument [i] >= '0' && argument [i] <= '9') {
            v *= 10;
            v += argument [i] - '0';
            ++i;
        }
        return (HANDLE) v;
    }
    return NULL;
}

void Main (PEB * peb) {
    auto commandline = GetCommandLine ();
    long retval = 0xA000'0000;

    HANDLE hStdIn = GetStdHandle (STD_INPUT_HANDLE);
    HANDLE hStdOut = GetStdHandle (STD_OUTPUT_HANDLE);
    HANDLE hRead = extract_handle_arg (commandline, L" in:");
    HANDLE hWrite = extract_handle_arg (commandline, L" out:");
    HANDLE hSection = extract_handle_arg (commandline, L" mmap:");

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
        if (auto view = (std::uint8_t *) MapViewOfFile (hSection, FILE_MAP_WRITE, 0, 0, 0)) {
            for (auto i = 0u; i != 4096; ++i) {
                view [i] = ((const std::uint8_t *) 0x7FFE0000) [i];
            }
            UnmapViewOfFile (view);
        }
    }

    Sleep (100);
    ExitProcess (retval | 0xF000'0000); // ben.dll
}
