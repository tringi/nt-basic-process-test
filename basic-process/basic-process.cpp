#include <Windows.h>
#include <winternl.h>

extern "C" {
    _Analysis_noreturn_
    DECLSPEC_NORETURN NTSYSAPI
    VOID NTAPI RtlExitUserProcess (_In_ NTSTATUS ExitStatus);

    _Kernel_entry_
    NTSYSCALLAPI
    NTSTATUS NTAPI NtBpDelayExecution (_In_ BOOLEAN Alertable, _In_ PLARGE_INTEGER DelayInterval);

}

void Main (PEB * peb) {
    LARGE_INTEGER delay;
    delay.QuadPart = -10'000'000; // 1s
    NtBpDelayExecution (FALSE, &delay);

    DWORD retval = 0xA0000000;
    auto last_char = peb->ProcessParameters->CommandLine.Buffer [peb->ProcessParameters->CommandLine.Length / 2 - 1];
    retval |= last_char;

    RtlExitUserProcess (retval);
}
