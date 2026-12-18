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

void Main () {
    LARGE_INTEGER delay;
    delay.QuadPart = -10'000'000; // 1s
    NtBpDelayExecution (FALSE, &delay);

    RtlExitUserProcess (0xAA112233);
}
