// Runs a test in a second process whose every thread is on a new desktop. Its
// windows are real, but the user never sees them and they never take focus.
#pragma once
#include <windows.h>
#include <sddl.h>
#include <string>

namespace PrivateDesktop {
inline std::wstring Quote(const std::wstring& argument) { return L"\"" + argument + L"\""; }

// Ends every process of the test with it, suspended ones too.
inline HANDLE KillOnCloseJob() {
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits));
    return job;
}

inline int Run(const std::wstring& arguments) {
    const std::wstring name = L"taskbar-suspend-test-" + std::to_wstring(GetCurrentProcessId());
    // As open as the user's desktop: AppContainers may use it.
    SECURITY_ATTRIBUTES security{sizeof(security)};
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:(A;;GA;;;WD)(A;;GA;;;AC)S:(ML;;NW;;;LW)", SDDL_REVISION_1,
                                                              &security.lpSecurityDescriptor, nullptr)) return 100;
    HDESK desktop = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, &security);
    LocalFree(security.lpSecurityDescriptor);
    if (!desktop) return 101;
    wchar_t executable[MAX_PATH]{};
    GetModuleFileNameW(nullptr, executable, MAX_PATH);
    std::wstring command = Quote(executable) + L" " + arguments;
    std::wstring location = L"WinSta0\\" + name;
    STARTUPINFOW startup{sizeof(startup)};
    startup.lpDesktop = location.data();
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    for (HANDLE handle : {startup.hStdOutput, startup.hStdError}) SetHandleInformation(handle, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    PROCESS_INFORMATION process{};
    HANDLE job = KillOnCloseJob();
    DWORD exitCode = 102;
    if (CreateProcessW(executable, command.data(), nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr, nullptr, &startup, &process)) {
        AssignProcessToJobObject(job, process.hProcess);
        ResumeThread(process.hThread);
        WaitForSingleObject(process.hProcess, INFINITE);
        GetExitCodeProcess(process.hProcess, &exitCode);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    CloseHandle(job);
    CloseDesktop(desktop);
    return static_cast<int>(exitCode);
}
}  // namespace PrivateDesktop
