#include <Windows.h>
#include <winternl.h>
#include <string_view>

using namespace std::literals;

extern "C" {
    _Analysis_noreturn_
    DECLSPEC_NORETURN NTSYSAPI
    VOID NTAPI RtlExitUserProcess (_In_ NTSTATUS ExitStatus);

    _Kernel_entry_
    NTSYSCALLAPI
    NTSTATUS NTAPI NtBpDelayExecution (_In_ BOOLEAN Alertable, _In_ PLARGE_INTEGER DelayInterval);

    _Kernel_entry_
    NTSYSCALLAPI
    NTSTATUS NTAPI NtBpWriteFile (
            _In_ HANDLE FileHandle,
            _In_opt_ HANDLE Event,
            _In_opt_ PIO_APC_ROUTINE ApcRoutine,
            _In_opt_ PVOID ApcContext,
            _Out_ PIO_STATUS_BLOCK IoStatusBlock,
            _In_reads_bytes_ (Length) PVOID Buffer,
            _In_ ULONG Length,
            _In_opt_ PLARGE_INTEGER ByteOffset,
            _In_opt_ PULONG Key
        );

    _Kernel_entry_
    NTSYSCALLAPI
    NTSTATUS NTAPI NtBpReadFile (
            _In_ HANDLE FileHandle,
            _In_opt_ HANDLE Event,
            _In_opt_ PIO_APC_ROUTINE ApcRoutine,
            _In_opt_ PVOID ApcContext,
            _Out_ PIO_STATUS_BLOCK IoStatusBlock,
            _Out_writes_bytes_ (Length) PVOID Buffer,
            _In_ ULONG Length,
            _In_opt_ PLARGE_INTEGER ByteOffset,
            _In_opt_ PULONG Key
        );
}

void sleep (long ms) {
    LARGE_INTEGER delay;
    delay.QuadPart = -10'000 * ms;
    NtBpDelayExecution (FALSE, &delay);
}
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

    if (hStdIn) retval |= 0x0100'0000;
    if (hStdOut) retval |= 0x0200'0000;

    char buffer [4096];
    LARGE_INTEGER byteOffset = { 0 };
    IO_STATUS_BLOCK ioStatus = { 0 };

    if (hStdIn) {
        if (NT_SUCCESS (NtBpReadFile (hStdIn, NULL, NULL, NULL, &ioStatus, buffer, sizeof buffer, &byteOffset, NULL))) {
            retval |= ioStatus.Information << 20;

            if (hStdOut) {
                byteOffset.QuadPart = 0;
                ioStatus = { 0 };

                auto ntE = NtBpWriteFile (hStdOut, NULL, NULL, NULL, &ioStatus, (void *) "TestStdReply", 12, &byteOffset, NULL);
                if (NT_SUCCESS (ntE)) {
                    retval |= 0x0400'0000;
                } else {
                    retval |= ntE & 0x00FFFFFF;
                }
            }
        }
    }

    if (hRead) {
        byteOffset.QuadPart = 0;
        ioStatus = { 0 };

        if (NT_SUCCESS (NtBpReadFile (hRead, NULL, NULL, NULL, &ioStatus, buffer, sizeof buffer, &byteOffset, NULL))) {
            retval |= ioStatus.Information << 16;

            if (hWrite) {
                byteOffset.QuadPart = 0;
                ioStatus = { 0 };

                auto ntE = NtBpWriteFile (hWrite, NULL, NULL, NULL, &ioStatus, (void *) "TestCmdLineReply", 16, &byteOffset, NULL);
                if (NT_SUCCESS (ntE)) {
                    retval |= 0x0800'0000;
                } else {
                    retval |= ntE & 0x00FFFFFF;
                }
            }
        }
    }

    sleep (100); // 0.1s
    ExitProcess (retval | 0xF000'0000); // ben.dll
    //RtlExitUserProcess (retval); // bpdll.dll
}
